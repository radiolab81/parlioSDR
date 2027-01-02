"""python3 -m unittest discover -s tools/pinplanner/tests"""
import shutil
import sys
import tempfile
import unittest
from pathlib import Path

HERE = Path(__file__).resolve()
sys.path.insert(0, str(HERE.parents[1]))
from model import DATA_SIGNALS, Repo, parse_defines, pin_findings  # noqa: E402

ROOT = HERE.parents[3]


class ModelTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        t = Path(self.tmp.name)
        for d in ("boards", "dac"):
            shutil.copytree(ROOT / d, t / d)
        self.repo = Repo(t)

    def tearDown(self):
        self.tmp.cleanup()

    def test_reads_boards_and_dacs(self):
        boards, dacs = self.repo.boards(), self.repo.dacs()
        self.assertEqual(len(boards), 13)
        self.assertEqual({k: d.bits for k, d in dacs.items()}, {"ad9744": 14, "r2r8": 8, "r2r10": 10})
        for b in boards.values():
            pos = b.header_positions()
            missing = [g for g in b.default_pins().values() if g >= 0 and g not in pos]
            self.assertEqual(missing, [], b.id)
            numbers = [p["pin"] for h in b.headers for r in h["rows"] for p in r if p]
            if b.id != "stamp_p4x":     # modules may have sides of unequal length
                self.assertEqual(len(numbers), sum(len(h["rows"]) * 2 for h in b.headers))

    def test_swap(self):
        p = self.repo.new_project("t", "module_dev_kit", "ad9744")
        p.assign("SD0", 1)
        self.assertEqual((p.pins["SD0"], p.pins["SD1"]), (1, 0))
        p.assign("SD0", -1)
        self.assertEqual((p.pins["SD0"], p.pins["SD1"]), (-1, 0))

    def test_checks(self):
        p = self.repo.new_project("t", "module_dev_kit", "ad9744")
        self.assertFalse([i for i in self.repo.validate(p) if i[0] != "info"])
        p.pins["SD0"] = p.pins["SD1"]
        p.pins["SD2"] = 31      # Ethernet MDC
        p.pins["SD3"] = 45      # SD card supply
        p.pins["SD4"] = -1
        found = {(lvl, sig) for lvl, sig, _ in self.repo.validate(p)}
        for want in (("error", "SD0"), ("error", "SD2"), ("warning", "SD3"), ("error", "SD4")):
            self.assertIn(want, found)
        with self.assertRaises(ValueError):
            self.repo.generate(p)

    def test_shipped_wirings_are_clean_at_16_bit(self):
        self.repo.create_dac("w16", "16 bit", 16, True, True, 40)
        for board in self.repo.boards():
            issues = self.repo.validate(self.repo.new_project("t", board, "w16"))
            self.assertEqual([i for i in issues if i[0] != "info"], [], board)

    def test_pin_findings(self):
        nano = self.repo.boards()["nano"]
        kinds = lambda g: {k for k, _ in pin_findings(nano, g)}
        for gpio in (0, 1, 7, 8, 53):
            self.assertIn("note", kinds(gpio), gpio)
        self.assertIn("caution", kinds(45))
        self.assertIn("console", kinds(37))
        self.assertEqual(kinds(22), set())

    def test_boards_without_ethernet(self):
        boards = self.repo.boards()
        for name in ("wifi6_db", "wifi6", "pico", "core_dev_kit", "core"):
            self.assertEqual(boards[name].eth_pins(), {}, name)
            self.assertEqual(boards[name].defines["BOARD_HAS_ETH"], 0, name)
        # same header positions on all PICO-format boards, so one HAT fits them all
        def positions(b):
            pos = boards[b].header_positions()
            return [pos[g].split()[-1] for s, g in boards[b].default_pins().items() if g >= 0]
        for name in ("wifi6_db", "wifi6", "pico", "core_dev_kit"):
            self.assertEqual(positions(name), positions("eth"), name)
        pads = [p["pin"] for h in boards["core"].headers for r in h["rows"] for p in r]
        self.assertEqual(sorted(pads), list(range(1, 77)))
        self.repo.create_board("b3", "x", "pico", "2 3")
        self.assertNotIn("BOARD_ETH_PHY_ADDR", (self.repo.root / "boards/b3/board.h").read_text())

    def test_olimex_and_stamp(self):
        boards = self.repo.boards()
        self.assertEqual(boards["olimex_devkit"].header_positions()[9], "EXT1 pin 10")
        self.assertEqual(boards["olimex_devkit"].header_positions()[20], "EXT2 pin 13")
        for name in ("olimex_devkit", "olimex_pc"):
            self.assertEqual(boards[name].eth_pins(), boards["eth"].eth_pins(), name)
        self.assertEqual(boards["olimex_pc"].defines["BOARD_HAS_USB"], 0)
        pads = [p["pin"] for h in boards["stamp_p4x"].headers for r in h["rows"] for p in r if p]
        self.assertEqual(sorted(pads), list(range(1, 66)))
        self.assertEqual(boards["stamp_p4x"].header_positions()[16], "U1 pin 27")

    def test_generate_and_reload(self):
        p = self.repo.new_project("t", "module_dev_kit", "r2r8")
        p.assign("SD0", 33)
        d = self.repo.generate(p)
        self.assertEqual(self.repo.load_project("t").pins, p.pins)
        defs = parse_defines((d / "board.h").read_text())
        self.assertEqual(defs["SD0"], 33)
        self.assertEqual(defs["TXD0_NUM"], 34)
        self.assertEqual([defs[s] for s in DATA_SIGNALS[1:8]], [1, 2, 3, 4, 5, 6, 20])
        frag = (d / "sdkconfig.defaults").read_text()
        self.assertIn("CONFIG_PARLIOSDR_DAC_R2R8=y", frag)
        self.assertIn('CONFIG_PARLIOSDR_BOARD_DIR="projects/t"', frag)

    def test_stale_sdkconfig_is_removed_only_on_change(self):
        p = self.repo.new_project("t", "eth", "ad9744")
        self.repo.generate(p)
        cfg = self.repo.root / "build_t" / "sdkconfig"
        cfg.parent.mkdir()
        cfg.write_text("x")
        self.repo.generate(p)
        self.assertTrue(cfg.exists())
        p.dac = "r2r10"
        self.repo.generate(p)
        self.assertFalse(cfg.exists())

    def test_new_board_and_dac(self):
        self.repo.create_dac("mydac", 'My "DAC"', 12, False, False, 20)
        self.repo.create_board("myboard", 'My "Board"', "eth", "3V3 5V\n2 3\n4 GND\n\n5 6\n14 15")
        dac, board = self.repo.dacs()["mydac"], self.repo.boards()["myboard"]
        self.assertEqual((dac.bits, dac.offset_binary, dac.max_clk_hz), (12, False, 20000000))
        self.assertEqual(len(board.headers), 2)
        self.assertEqual(board.default_pins()["SD0"], 2)
        self.assertEqual(board.default_pins()["DAC_CLK"], -1)
        for bad in ("A", "../x", "1x", ""):
            with self.assertRaises(ValueError):
                self.repo.create_dac(bad, "", 8, True, True, 40)
        with self.assertRaises(ValueError):
            self.repo.create_board("b2", "", "eth", "only_one_label")
        p = self.repo.new_project("t", "eth", "mydac")
        self.assertIn('CONFIG_PARLIOSDR_DAC_DIR="dac/mydac"', self.repo.sdkconfig_fragment(p))


if __name__ == "__main__":
    unittest.main()
