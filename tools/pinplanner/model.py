"""Data model of the parlioSDR pin planner (no Qt in here).

Reads boards/<id>/ (board.h, layout.json) and dac/<id>/ (dac_<id>.c), keeps the wiring in
projects/<name>/project.json and generates projects/<name>/board.h and sdkconfig.defaults.
"""
import json
import re
from dataclasses import dataclass, field
from pathlib import Path

DATA_SIGNALS = [f"SD{i}" for i in range(16)]
SIGNALS = DATA_SIGNALS + ["DAC_CLK", "ADC_CLK"]
DEFINE_OF = {**{s: s for s in DATA_SIGNALS}, "DAC_CLK": "DAC_CLK_PIN", "ADC_CLK": "ADC_CLK_PIN"}
ETH_DEFINES = ["SMI_GPIO_MDC_NUM", "SMI_GPIO_MDIO_NUM", "TX_EN_NUM", "TXD0_NUM", "TXD1_NUM",
               "CRS_DV_NUM", "RXD0_NUM", "RXD1_NUM", "REF_CLK_NUM", "PHY_RESET_NUM"]
MAX_GPIO = 54
ID_RE = re.compile(r"^[a-z][a-z0-9_]{0,23}$")
DEFINE_RE = re.compile(r'^[ \t]*#define[ \t]+(\w+)[ \t]+(-?\d+|"[^"\n]*")', re.M)
# DACs that have their own entry in main/Kconfig.projbuild; all others are selected by directory
BUILTIN_DACS = {"ad9744": "AD9744", "r2r8": "R2R8", "r2r10": "R2R10"}


def check_id(name):
    if not ID_RE.match(name):
        raise ValueError(f"'{name}': use a-z, 0-9 and _, start with a letter, at most 24 characters")


def parse_defines(text):
    return {k: (v[1:-1] if v.startswith('"') else int(v)) for k, v in DEFINE_RE.findall(text)}


def set_define(text, name, value):
    """Replace the value of a #define (and drop the old trailing comment), or append it."""
    val = f'"{value}"' if isinstance(value, str) else str(value)
    pat = re.compile(rf"^([ \t]*#define[ \t]+{name}[ \t]+)[^\r\n]*", re.M)
    if pat.search(text):
        return pat.sub(lambda m: m.group(1) + val, text, count=1)
    head, sep, tail = text.rpartition("#endif")
    return f"{head}#define {name} {val}\n{sep}{tail}" if sep else f"{text}\n#define {name} {val}\n"


@dataclass
class Board:
    id: str
    path: Path
    header_text: str
    defines: dict
    headers: list
    reserved: dict      # gpio -> used otherwise on the board (warning)
    notes: dict         # gpio -> connected to something else (info)

    @property
    def name(self):
        return self.defines.get("BOARD_NAME", self.id)

    def default_pins(self):
        return {s: self.defines.get(DEFINE_OF[s], -1) for s in SIGNALS}

    def eth_pins(self):
        return {self.defines[d]: d for d in ETH_DEFINES if self.defines.get(d, -1) >= 0}

    def header_positions(self):
        """gpio -> 'P6 pin 7'; a pin may name its own "header" if the two columns are separate strips"""
        pos = {}
        for h in self.headers:
            for row in h["rows"]:
                for pin in row:
                    m = pin and re.fullmatch(r"GPIO(\d+)", pin["label"])
                    if m:
                        pos[int(m.group(1))] = f"{pin.get('header') or h['name'].split()[0]} pin {pin['pin']}"
        return pos


def pin_findings(board, gpio):
    """What is known about a GPIO apart from the wiring, as (kind, text); the text follows 'GPIO<n>'.

    kind: 'caution' = better keep free, 'console' = UART0, 'note' = has another function, usually usable.
    """
    out = []
    if gpio in board.reserved:
        out.append(("caution", f": {board.reserved[gpio]}"))
    if gpio in board.notes:
        out.append(("note", f": {board.notes[gpio]}"))
    if gpio in (37, 38):
        out.append(("console", " is the UART0 console"))
    if gpio in (24, 25):
        out.append(("note", " belongs to USB-Serial-JTAG (switched off in sdkconfig.defaults)"))
    if 34 <= gpio <= 38 and gpio not in board.eth_pins():
        out.append(("note", " is a strapping pin"))
    return out


@dataclass
class Dac:
    id: str
    title: str
    bits: int
    offset_binary: bool
    latch_rising: bool
    max_clk_hz: int

    @property
    def latched(self):
        return not self.id.startswith("r2r")


@dataclass
class Project:
    name: str
    board: str
    dac: str
    pins: dict = field(default_factory=dict)

    def signal_on(self, gpio):
        return next((s for s, g in self.pins.items() if g == gpio and gpio >= 0), None)

    def assign(self, signal, gpio):
        """Put 'signal' on 'gpio'. A signal already using that GPIO gets the old one (swap)."""
        old = self.pins.get(signal, -1)
        other = self.signal_on(gpio)
        if other and other != signal:
            self.pins[other] = old
        self.pins[signal] = gpio


class Repo:
    def __init__(self, root):
        self.root = Path(root).resolve()
        if not (self.root / "boards").is_dir() or not (self.root / "dac").is_dir():
            raise FileNotFoundError(f"{self.root} is not a parlioSDR tree (boards/ and dac/ missing)")

    # ---- reading ---------------------------------------------------------
    def boards(self):
        out = {}
        for d in sorted((self.root / "boards").iterdir()):
            h = d / "board.h"
            if not h.is_file():
                continue
            text = h.read_text(encoding="utf-8")
            lay = d / "layout.json"
            data = json.loads(lay.read_text(encoding="utf-8")) if lay.is_file() else {}
            out[d.name] = Board(d.name, d, text, parse_defines(text), data.get("headers", []),
                                *({int(k): v for k, v in data.get(key, {}).items()} for key in ("reserved", "notes")))
        return out

    def dacs(self):
        out = {}
        for d in sorted((self.root / "dac").iterdir()):
            src = d / f"dac_{d.name}.c"
            if d.name == "generic" or not src.is_file():    # generic is configured in menuconfig
                continue
            text = src.read_text(encoding="utf-8")

            def get(key, default):
                m = re.search(rf"\.{key}\s*=\s*(\w+)", text)
                return m.group(1) if m else default

            readme = d / "README.md"
            title = d.name
            if readme.is_file():
                title = readme.read_text(encoding="utf-8").partition("\n")[0].lstrip("# ").strip() or title
            out[d.name] = Dac(d.name, title, int(get("bits", "14")), get("offset_binary", "false") == "true",
                              get("latch_rising", "false") == "true", int(get("max_clk_hz", "40000000")))
        return out

    def projects(self):
        d = self.root / "projects"
        return sorted(p.parent.name for p in d.glob("*/project.json")) if d.is_dir() else []

    def new_project(self, name, board_id, dac_id):
        return Project(name, board_id, dac_id, self.boards()[board_id].default_pins())

    def load_project(self, name):
        check_id(name)
        data = json.loads((self.root / "projects" / name / "project.json").read_text(encoding="utf-8"))
        pins = {s: int(data["pins"].get(s, -1)) for s in SIGNALS}
        return Project(name, data["board"], data["dac"], pins)

    # ---- checks ----------------------------------------------------------
    def validate(self, prj):
        """List of (level, signal or None, text); level is 'error', 'warning' or 'info'."""
        boards, dacs = self.boards(), self.dacs()
        if prj.board not in boards:
            return [("error", None, f"unknown board '{prj.board}'")]
        if prj.dac not in dacs:
            return [("error", None, f"unknown DAC '{prj.dac}'")]
        board, dac = boards[prj.board], dacs[prj.dac]
        out = []
        if not ID_RE.match(prj.name):
            out.append(("error", None, "project name: use a-z, 0-9 and _, start with a letter"))
        used = {}
        for s in SIGNALS:
            g = prj.pins.get(s, -1)
            if g >= 0:
                used.setdefault(g, []).append(s)
        wired = set(DATA_SIGNALS[:dac.bits]) | {"DAC_CLK"}
        eth, pos = board.eth_pins(), board.header_positions()
        ldo_ok = board.defines.get("BOARD_IO_3V3_FIXED") == 1 or (
            board.defines.get("BOARD_IO_LDO_CHAN", -1) >= 0 and board.defines.get("BOARD_IO_LDO_MV") == 3300)
        for s in SIGNALS:
            g = prj.pins.get(s, -1)
            if g < 0:
                if s in DATA_SIGNALS[:dac.bits]:
                    out.append(("error", s, f"{s} is needed by the {dac.bits} bit DAC but has no GPIO"))
                elif s == "DAC_CLK" and dac.latched:
                    out.append(("warning", s, "DAC_CLK is not assigned, this DAC needs a clock"))
                continue
            # lines above the DAC width are only driven in raw mode with a 16 bit bus
            level = "warning" if s in wired else "info"
            if g > MAX_GPIO:
                out.append(("error", s, f"GPIO{g} does not exist on the ESP32-P4"))
                continue
            if len(used[g]) > 1:
                out.append(("error", s, f"GPIO{g} is used by {', '.join(used[g])}"))
            if g in eth:
                out.append(("error", s, f"GPIO{g} is an Ethernet pin ({eth[g]})"))
            for kind, text in pin_findings(board, g):
                out.append(("info" if kind == "note" else level, s, f"GPIO{g}{text}"))
            if 39 <= g <= 48 and not ldo_ok:
                out.append((level, s, f"GPIO{g} needs the I/O LDO at 3300 mV (board.h)"))
            if pos and g not in pos:
                out.append((level, s, f"GPIO{g} is not on a pin header of this board"))
        return out

    # ---- writing ---------------------------------------------------------
    def board_header(self, prj):
        board = self.boards()[prj.board]
        text = board.header_text.replace("\r\n", "\n")
        for s in SIGNALS:
            text = set_define(text, DEFINE_OF[s], prj.pins.get(s, -1))
        text = set_define(text, "BOARD_NAME", f"{board.name} [{prj.name}]")
        return (f"// Generated by tools/pinplanner from boards/{prj.board}/board.h - do not edit,\n"
                f"// change the wiring in the pin planner instead (project.json).\n{text}")

    def sdkconfig_fragment(self, prj):
        lines = ["# Generated by tools/pinplanner",
                 "CONFIG_PARLIOSDR_BOARD_CUSTOM=y",
                 f'CONFIG_PARLIOSDR_BOARD_DIR="projects/{prj.name}"']
        if prj.dac in BUILTIN_DACS:
            lines.append(f"CONFIG_PARLIOSDR_DAC_{BUILTIN_DACS[prj.dac]}=y")
        else:
            lines += ["CONFIG_PARLIOSDR_DAC_CUSTOM=y", f'CONFIG_PARLIOSDR_DAC_DIR="dac/{prj.dac}"']
        return "\n".join(lines) + "\n"

    def save_project(self, prj):
        check_id(prj.name)
        d = self.root / "projects" / prj.name
        d.mkdir(parents=True, exist_ok=True)
        data = {"board": prj.board, "dac": prj.dac, "pins": {s: prj.pins.get(s, -1) for s in SIGNALS}}
        (d / "project.json").write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")
        return d

    def generate(self, prj):
        errors = [t for lvl, _, t in self.validate(prj) if lvl == "error"]
        if errors:
            raise ValueError("\n".join(errors))
        d = self.save_project(prj)
        (d / "board.h").write_text(self.board_header(prj), encoding="utf-8")
        frag, text = d / "sdkconfig.defaults", self.sdkconfig_fragment(prj)
        if not frag.is_file() or frag.read_text(encoding="utf-8") != text:
            frag.write_text(text, encoding="utf-8")
            # defaults are only read when there is no sdkconfig yet
            (self.root / f"build_{prj.name}" / "sdkconfig").unlink(missing_ok=True)
        return d

    def build_args(self, prj):
        """Arguments for idf.py, to be run in the project root."""
        b = f"build_{prj.name}"
        return ["-B", b, "-D", f"SDKCONFIG={b}/sdkconfig",
                "-D", f"SDKCONFIG_DEFAULTS=sdkconfig.defaults;projects/{prj.name}/sdkconfig.defaults", "build"]

    def build_command(self, prj):
        return "idf.py " + " ".join(f'"{a}"' if ";" in a else a for a in self.build_args(prj))

    # ---- new boards and DACs --------------------------------------------
    def create_dac(self, dac_id, title, bits, offset_binary, latch_rising, max_clk_mhz):
        check_id(dac_id)
        if bits not in (8, 10, 12, 14, 16):
            raise ValueError("resolution must be 8, 10, 12, 14 or 16 bit")
        if not 1 <= max_clk_mhz <= 40:
            raise ValueError("maximum clock: 1 ... 40 MHz")
        d = self.root / "dac" / dac_id
        if d.exists():
            raise ValueError(f"dac/{dac_id} already exists")
        title = " ".join(title.split()) or dac_id
        (d / "hardware").mkdir(parents=True)
        b = lambda v: "true" if v else "false"
        code = "offset binary" if offset_binary else "two's complement"
        (d / f"dac_{dac_id}.c").write_text(
            f'/* Created by tools/pinplanner */\n#include "dac.h"\n\nconst dac_desc_t dac = {{\n'
            f'    .name = "{dac_id}",\n    .bits = {bits},\n    .offset_binary = {b(offset_binary)},\n'
            f'    .latch_rising = {b(latch_rising)},\n    .max_clk_hz = {int(max_clk_mhz * 1e6)},\n}};\n',
            encoding="utf-8")
        (d / "README.md").write_text(
            f"# {title}\n\n{bits} bit, {code}, data latched on the "
            f"{'rising' if latch_rising else 'falling'} clock edge, up to {max_clk_mhz:g} MHz.\n"
            "Wire the data right-aligned to SD0..SD(n-1). Create the wiring with tools/pinplanner.\n",
            encoding="utf-8")
        (d / "hardware" / "README.md").write_text(f"# Board design {title}\n\nStill empty.\n", encoding="utf-8")

    def create_board(self, board_id, name, template, header_text, ldo_mv=3300, phy_addr=1):
        """header_text: one line per header row, 'left right' (e.g. 'GPIO7 GND'), blank line = next header."""
        check_id(board_id)
        d = self.root / "boards" / board_id
        if d.exists():
            raise ValueError(f"boards/{board_id} already exists")
        name = " ".join(name.replace('"', "'").replace("\\", "/").split()) or board_id
        headers = parse_header_text(header_text)
        tpl = self.boards()[template]
        eth = tpl.eth_pins()
        free = []
        for h in headers:
            for row in h["rows"]:
                for pin in row:
                    m = pin and re.fullmatch(r"GPIO(\d+)", pin["label"])
                    if m and int(m.group(1)) <= MAX_GPIO and int(m.group(1)) not in eth \
                            and int(m.group(1)) not in (37, 38) and int(m.group(1)) not in free:
                        free.append(int(m.group(1)))
        text = tpl.header_text.replace("\r\n", "\n")
        for s in DATA_SIGNALS + ["DAC_CLK"]:
            text = set_define(text, DEFINE_OF[s], free.pop(0) if free else -1)
        text = set_define(text, "ADC_CLK_PIN", -1)
        text = set_define(text, "BOARD_NAME", name)
        text = set_define(text, "BOARD_IO_LDO_MV", int(ldo_mv))
        has_eth = tpl.defines.get("BOARD_HAS_ETH", 1) != 0
        if has_eth:
            text = set_define(text, "BOARD_ETH_PHY_ADDR", int(phy_addr))
        d.mkdir(parents=True)
        check = "check the Ethernet pins" if has_eth else "no Ethernet (USB only)"
        (d / "board.h").write_text(f"// Created by tools/pinplanner from boards/{template} - {check}.\n{text}",
                                   encoding="utf-8")
        (d / "layout.json").write_text(json.dumps({"headers": headers, "reserved": {}, "notes": {}}, indent=1) + "\n",
                                       encoding="utf-8")
        note = (f"Ethernet pins were copied from [boards/{template}](../{template}/); check them." if has_eth else
                f"Without Ethernet, like [boards/{template}](../{template}/): the host connects over USB.")
        (d / "README.md").write_text(f"# {name}\n\nCreated with tools/pinplanner. {note}\n", encoding="utf-8")


def parse_header_text(text):
    headers, rows = [], []

    def flush():
        if rows:
            headers.append({"name": f"J{len(headers) + 1} ({len(rows) * 2} pin)", "rows": list(rows)})
            rows.clear()

    for line in text.splitlines():
        parts = line.replace(",", " ").split()
        if not parts:
            flush()
            continue
        if len(parts) != 2:
            raise ValueError(f"header line '{line.strip()}': expected two labels (left right)")
        labels = [f"GPIO{p}" if p.isdigit() else p.upper() for p in parts]
        n = len(rows) * 2
        rows.append([{"pin": n + 1, "label": labels[0]}, {"pin": n + 2, "label": labels[1]}])
    flush()
    if not headers:
        raise ValueError("no header rows given")
    return headers
