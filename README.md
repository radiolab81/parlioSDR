# parlioSDR V3 [ESP32 based Software-Defined-Radio TX, with optional software-DUC]

Baseband/RF over Ethernet - powered by ESP32-P4 PARLIO/Parallel IO Interface (DMA - driven).

![main01](/www/schematic.jpg)


Original author: radiolab81. Extensions by CPG-Archive:

- **v1** (RL81): initial version
- **v2** (RL81): software-DUC
- **v3.0** (CPG, 26.12.2026): interface optimized for active DAC chips, data communication either via LAN (DHCP or Link Local operation) or USB interface, device identification by parliosdr-xxxxxx.local (see [Changes December 2026](#changes-december-2026-esp32-p4-rev-31-waveshare-esp32-p4-module-dev-kit-14-bit-ad9744) below)
- **v3.1** (RL81, 29.12.2026): DAC abstraction layer and board selection, both chosen in `idf.py menuconfig`, plus fixes (see [Changes in v3.1](#changes-in-v31))
- **v3.2** (RL81, 29.12.2026): new Qt pin planner to wire boards and DACs graphically ([tools/pinplanner](tools/pinplanner/)), data lines moved off the SD card and ESP32-C6 reset pins (NANO and WIFI6 boards need rewiring), and `raw` mode now starts with a bus width matching the DAC.
- **v3.2.1** (RL81, 01.01.2027): support for five boards without Ethernet (WIFI6-DB, WIFI6, Pico, Core-DEV-KIT, Core module), network via USB-NCM only.
- **v3.2.2** (RL81, 02.01.2027): three more boards, Olimex ESP32-P4-DevKit (LAN and USB), Olimex ESP32-P4-PC (LAN only) and M5Stack Stamp-P4X (USB only), with console and flashing over USB-C via the `sdkconfig.board` file of each board.

For high-speed connection of a DAC/ADC in SDR applications, some new MCUs from Espressif, like the ESP32-P4, offer the PARLIO/Parallel IO Interface.
https://docs.espressif.com/projects/esp-idf/en/stable/esp32p4/api-reference/peripherals/parlio/index.html

This interface is very well suited for price-sensitive experiments (rx and tx) in the field of software-defined radio.
The project shown here is a feasibility study on how to send such baseband or RF data from an application like GNU Radio or Cohiradia to an ESP32-P4 via Ethernet.

Although Espressif's new microcontrollers (S31 ...) are Gigabit-capable and can therefore be a good alternative to the smisdr (Raspberry 4 / https://github.com/radiolab81/smisdr), the existing P4 dev-boards are not making use of this yet, so the bandwidth is still somewhat limited, but it is sufficient for projects such as:


**COHI-Player-Universal** (https://github.com/CPG-Archive/COHI-Player-Universal)

**COHIWizard** (https://github.com/hermy-sf/COHIWizard/tree/cohiwizard_v2.3)

**Cohiradia** (https://github.com/radiolab81/COHIRADIAStreamer) 

**AMWaveSynth** (https://github.com/radiolab81/AMWaveSynth) 

As an alternative to Ethernet, the USB 2.0 high-speed port can be used (USB-NCM, see [Network](#network-lan-link-local-mdns-and-usb-december-2026)), which raises the throughput. For further work on USB see also https://github.com/radiolab81/parlioSDRUSB

The parlioSDR represents a very cost-effective approach/replacement to the obsolete FL2000 USB-VGA adapter (8-bit only) up to the STEMlab (14-bit). Usable DACs range from simple 8-10 bit R2R-ladder-DACs to common 12-14 bit parallel-DACs (and ADCs) from manufacturers like Analog, Microchip, or TI. The ability to easily build your own HATs with the desired bit width provides access to all frequency ranges within signal bandwidth corresponding to the PARLIO-Interface.

The project is built with ESP-IDF 6.1, so these few lines do the job. Chip revision, CPU clock and PSRAM come from
`sdkconfig.defaults`; select your board and DAC in `menuconfig` (menus "parlioSDR Board" and "parlioSDR DAC").
The defaults are the ESP32-P4-Module-DEV-KIT with an AD9744.

```console
idf.py menuconfig

idf.py build

idf.py -p YOUR_PORT flash

idf.py -p YOUR_PORT monitor
```
Immediately after starting, parlioSDR waits for an IP address. It takes one from a DHCP server and, without a DHCP server,
a link-local address 169.254.x.x after approx. 9 s; it announces itself via mDNS and can also be connected via USB
instead of Ethernet (see "Network: LAN, link-local, mDNS and USB" below).

A typical start looks like this (shortened; the log messages of the firmware are in German):

```
PARLIOSDR: Board: Waveshare ESP32-P4-Module-DEV-KIT
PARLIOSDR: DAC: ad9744, 14 Bit
DACOUT: raw (ad9744): 16 Leitungen, 16-Bit-Bus, 5.000 MSPS (Takt: PLL_F160M, Teiler 32.00)
PARLIOSDR: Control-Server lauscht auf Port 5000
PARLIOSDR: Warte auf TCP Daten-Verbindung (Port 1234)...
PARLIOSDR: Ethernet OK! IP: 192.168.1.71
```
Don't be confused— RAW mode only supports **8 or 16 bits**, because in addition to transmitting actual **RF samples ranging from 8 to 14 bits**, it is also used for the FPGA-DUC, which **always requires 16 bits due to in-band signaling**! The RAW mode does not distinguish between the transmitted content here!

After switching to **soft-DUC mode**, you will see the current bitwidth being used to the DAC; the in-band signaling is handled internally here and does not need to be transferred to an FPGA. 
> In `duc` mode only these n pins (and the clock pin) are driven; the pins above stay free.

```
I (203076) PARLIOSDR-DUC: Software-DUC: Daten-Client verbunden (14 Bit, Offset-Binary, AGC, maxrate 10.0 MHz)
I (203141) DACOUT: DUC (ad9744): 14 Leitungen, 16-Bit-Bus, 5.000 MSPS (Takt: PLL_F160M, Teiler 32.00)
I (203142) PARLIOSDR-DUC: DUC-Ausgang: 14 Bit, Ring 4880 KiB
I (203145) PARLIOSDR-DUC: 14-Bit-DAC rechtsbuendig an D0..D13 (16-Bit-Bus, wie im COHIRADIAStreamer)
```

A client that is configured incorrectly displays a warning.
```
W (174917) PARLIOSDR: raw: width 8 passt nicht zum DAC (ad9744, 14 Bit), Daten gehen 1:1 an den Bus. I/Q-Strom ohne FPGA: "mode duc"; fertige HF-Samples: DAC-Breite im Client pruefen
I (174922) PARLIOSDR: Control Befehl empfangen, rekonfiguriere PARLIO...
I (174929) DACOUT: raw (ad9744): 8 Leitungen, 8-Bit-Bus, 5.000 MSPS (Takt: PLL_F160M, Teiler 32.00)
```

The next example, with an 8-bit DAC installed, also displays a warning. For real RF samples, the client should preferably be set to width 8; however, for a real DAC behind an FPGA, the engine is configured correctly, since the 16-bit in-band signal must be sent to an FPGA, and the FPGA-DUC handles the scaling to 8 bits for the DAC.

```
I (352651) PARLIOSDR: Warte auf TCP Daten-Verbindung (Port 1234)...
I (353459) PARLIOSDR: Daten-Client verbunden. Stream beginnt...
W (353460) PARLIOSDR: raw: width 16 passt nicht zum DAC (r2r8, 8 Bit), Daten gehen 1:1 an den Bus. I/Q-Strom ohne FPGA: "mode duc"; fertige HF-Samples: DAC-Breite im Client pruefen
I (353470) PARLIOSDR: Control Befehl empfangen, rekonfiguriere PARLIO...
I (353492) DACOUT: raw (r2r8): 16 Leitungen, 16-Bit-Bus, 2.500 MSPS (Takt: PLL_F160M, Teiler 64.00)
```

In Soft-DUC mode, only the bit width of the DAC installed on the ESP32 is used.

```
I (395648) PARLIOSDR: Warte auf TCP Daten-Verbindung (Port 1234)...
I (398649) PARLIOSDR: Modus -> DUC (Software-Hochmischer)
I (398651) PARLIOSDR-DUC: Software-DUC: Daten-Client verbunden (8 Bit, Offset-Binary, AGC, maxrate 10.0 MHz)
I (398687) DACOUT: DUC (r2r8): 8 Leitungen, 8-Bit-Bus, 5.000 MSPS (Takt: PLL_F160M, Teiler 32.00)
```

Like the smisdr, it expects the RF data stream on port 1234, and can listen for the same control commands via port 5000, just like its larger Raspberry Pi sibling.

for example:

```console
echo -n "rate 5"    | nc -w 1 192.168.1.71 5000    # sample rate 5 MSPS
echo -n "rate 10"   | nc -w 1 192.168.1.71 5000    # sample rate 10 MSPS
echo -n "rate 12.5" | nc -w 1 192.168.1.71 5000    # sample rate 12.5 MSPS
echo -n "width 8"   | nc -w 1 192.168.1.71 5000    # 8 bit bus
echo -n "width 16"  | nc -w 1 192.168.1.71 5000    # 16 bit bus
```

At start the `raw` mode uses 5 MSPS and a bus width that matches the selected DAC (8 bit for an 8 bit DAC, otherwise
16 bit). A client that sends 8 bit samples to a wider DAC has to set `width 8`.

Apps like COHIRADIAStreamer (https://github.com/radiolab81/COHIRADIAStreamer) will do the config on-the-fly.

The pin assignment of the header to the DAC (or ADC) is listed per board in [boards/](boards/).

## Two modes: pass-through or software DUC

parlioSDR streams samples from the network (Ethernet or USB) to a parallel DAC through the ESP32-P4 PARLIO
peripheral. Since v2 it can run in two modes, switchable at runtime on the control port:

| | `raw` (default) | `duc` |
|---|---|---|
| Input on port 1234 | finished RF samples, or I/Q for an FPGA | I/Q stream of the COHIRADIAStreamer *I/Q engine* |
| What the ESP32 does | passes the stream 1:1 into the PARLIO DMA ring | interpolates (half-band filters + linear ramp), mixes up with a LUT NCO (`I·cos − Q·sin`) and drives the DAC |
| Up-conversion | on the PC, or in the FPGA | on the ESP32 |
| Extra hardware | none (or FPGA) | none |
| Switch | `echo -n "mode raw" \| nc -w 1 <ip> 5000` | `echo -n "mode duc" \| nc -w 1 <ip> 5000` |

In `duc` mode the ESP32 takes over the job of the FPGA: it decodes the in-band commands (`S` = shift,
`R` = sample rate), interpolates, mixes up and drives the DAC itself. Both modes use the same output stage
(`main/dac_out.c`).
Tested with 8 to 14 bit DACs in both modes, at 250 kSps and 1.25 MSps input, and up to shortwave
(for example a 6.09 MHz carrier at 10 MSPS using the first image, which needs a band-pass filter).
See [Software DUC mode](#software-duc-mode-iq-in-mixed-rf-out---instead-of-an-fpga) for commands, limits and CPU load.

## Software DUC mode (I/Q in, mixed RF out - instead of an FPGA)

The DSP core (`sdr_dsp.c`) and the rate planner (`sdr_plan.c`) come from the
[COHI-Player-ESP32](https://github.com/radiolab81/COHI-Player-ESP32) (player from SD card). The DSP core has been
extended here, see [Changes December 2026](#changes-december-2026-esp32-p4-rev-31-waveshare-esp32-p4-module-dev-kit-14-bit-ad9744).

```
echo -n "mode duc" | nc -w 1 192.168.1.71 5000      # switch to the software DUC
echo -n "mode raw" | nc -w 1 192.168.1.71 5000      # back to pass-through (restores the last rate/width)
echo -n "mode"     | nc -w 1 192.168.1.71 5000      # query
```

Select the **I/Q engine** in the streamer as you do for an FPGA. Nothing else changes on the PC side.
The stream is the same as for the FPGA (16-bit little-endian words, tag in bit 15:14):

| tag | meaning |
|---|---|
| `00` / `01` | I / Q sample, 14 bit two's complement (the DUC scales it back to 16 bit) |
| `10` | command word: index 63 = start command (`'S'` shift, `'R'` input sample rate), index 0..3 = FTW bytes (LSB first) |
| `11` | execute (`'E'`) |

`S` and `R` carry an FTW relative to the 50 MHz FPGA clock (`DUC_FPGA_REF_HZ` in `duc_proto.h`, same as `calculate_ftw()` in the
streamer). The DUC converts them back to Hz, so the **exact** input sample rate and shift come from the stream. A new `S` in
the stream retunes without a gap (phase continuous); a new `R` re-plans the output clock (rest of the old signal is played out first).

What the existing control commands mean in `duc` mode:

* `rate x` (the streamer sends the bus rate = 2·fs, rounded to 0.1 MSPS) is only remembered as a fallback in case the stream contains no `R`.
* `width x` (the streamer always sends 16 = bus width to the FPGA) is ignored. The resolution of the DAC is fixed at compile time (selected DAC, see [DAC and board selection](#dac-and-board-selection)).

Additional commands (every answer ends with a newline, so `nc` shows it):

```
duc status                 settings and, during a session, fs / shift / N / PARLIO clock / load of both cores /
                           mixer share of core 1 / parser load / time the DSP waits for data / lead / underruns / gain
duc offset on|off          offset binary (unsigned DACs / R2R ladders: on)
duc gain auto|0.01..4.0    AGC (default, target 50 %, time constants 0.5 s peak / 2 s gain) or fixed gain - takes effect live
duc cores auto|1|2         mixer on one or two cores (auto: second core if estimated load >= 50 %, `DUC_AUTO_2CORE_PCT`;
                           with two cores the split is regulated per block so that both cores finish at the same time)
duc maxrate <MHz>          highest allowed PARLIO clock (default 10 MHz)
```
Everything except `duc gain` takes effect with the next data connection. (`duc bits` / `duc width` only report the compile-time value.)

Output rate: `Fs_out = N · fs`, N = 4, 8, 12, … the smallest N for which `Fs_out` divides 160 MHz exactly and the carrier plus
sideband stay below Nyquist (see the COHI-Player-ESP32 README for the table, the load estimates and the alias case). A warning
is logged when the signal can only be generated as an alias/image, or when the load is too high.
Ring handling is the same as in the player: the write pointer is kept ~60..100 ms ahead of the DMA, underruns are counted
(`duc status`) and never replay old data. If the client stays connected but stops sending, the DUC keeps writing silence
ahead of the DMA; when the client disconnects, the rest is played out and then the whole ring is cleared.

Building: nothing to configure; `main/CMakeLists.txt` compiles `sdr_dsp.c` with `-O3` (the esp32 project default is `-Os`).
To boot straight into the DUC, set the default of `PARLIOSDR_DEFAULT_MODE` in `main/main.c` to `SDR_MODE_DUC`. Notes:

* `sdkconfig.defaults` holds all settings that differ from the ESP-IDF defaults (ESP32-P4 rev >= 3.01 at 400 MHz,
  PSRAM 200 MHz, flash size 16 MB, console on UART0 only, `-O2`, 1000 Hz tick, TCP window, AutoIP, USB-NCM, mDNS).
  `sdkconfig` is generated from it and is not part of the repository; delete an old one after changing the defaults.
  `./check_settings.sh` lists the relevant values.
* Waveshare boards: GPIO39..GPIO48 are supplied by the internal LDO channel 4 (`ESP_LDO_VO4`, 1.8 V by default).
  `app_main()` sets it to the voltage given in `board.h` (3.3 V), otherwise these pins cannot drive a 3.3 V DAC. On the ESP32-P4-Module-DEV-KIT,
  GPIO45 switches the SD card supply and GPIO54 resets the on-board ESP32-C6 - do not use them as data pins
  (see "Changes December 2026").

Host tests (no hardware): `test/host_duc.c` builds the stream exactly like `DspWorker::run_IQ_engine`, checks the parser with
random chunking (1 byte … 1.5 kB), error cases, FTW conversion, and runs parser → planner → DSP; `test/analyze_duc.py` checks the spectrum.
The test also covers the FAST path and the split point of the two-core mode.

```
gcc -O2 -I main -o test/host_duc test/host_duc.c main/duc_proto.c main/sdr_dsp.c main/sdr_plan.c -lm
./test/host_duc /tmp/duc_out.bin && python3 test/analyze_duc.py /tmp/duc_out.bin
```

## DAC and board selection

DAC and board are wired permanently, so both are selected at compile time with `idf.py menuconfig` (no source edits).

**Menu "parlioSDR DAC"** - each DAC has a folder with its description, wiring and board design:

| menuconfig | folder | bits |
|---|---|---|
| AD9744 (default) | [dac/ad9744](dac/ad9744/) | 14 |
| R2R ladder, 8 bit | [dac/r2r8](dac/r2r8/) | 8 |
| R2R ladder, 10 bit | [dac/r2r10](dac/r2r10/) | 10 |
| Other parallel DAC | [dac/generic](dac/generic/) | 8, 10, 12, 14 or 16, set in menuconfig |

![dac_menucfg1](/www/dac_menucfg1.png)

![dac_menucfg2](/www/dac_menucfg2.png)

![dac_menucfg3](/www/dac_menucfg3.png)

**Menu "parlioSDR Board"** - each board has a folder with `board.h` (pin assignment, I/O voltage, PHY address):

| menuconfig | folder |
|---|---|
| Waveshare ESP32-P4-Module-DEV-KIT (default) | [boards/module_dev_kit](boards/module_dev_kit/) |
| Waveshare ESP32-P4-NANO | [boards/nano](boards/nano/) |
| Waveshare ESP32-P4-WIFI6-DEV-KIT | [boards/wifi6_dev_kit](boards/wifi6_dev_kit/) |
| Waveshare ESP32-P4-WIFI6-POE-ETH | [boards/wifi6_poe_eth](boards/wifi6_poe_eth/) |
| Waveshare ESP32-P4-ETH | [boards/eth](boards/eth/) |
| Waveshare ESP32-P4-WIFI6-DB, USB only | [boards/wifi6_db](boards/wifi6_db/) |
| Waveshare ESP32-P4-WIFI6, USB only | [boards/wifi6](boards/wifi6/) |
| Waveshare ESP32-P4-Pico, USB only | [boards/pico](boards/pico/) |
| Waveshare ESP32-P4-Core-DEV-KIT, USB only | [boards/core_dev_kit](boards/core_dev_kit/) |
| Waveshare ESP32-P4-Core (module), USB only | [boards/core](boards/core/) |
| Olimex ESP32-P4-DevKit | [boards/olimex_devkit](boards/olimex_devkit/) |
| Olimex ESP32-P4-PC, LAN only | [boards/olimex_pc](boards/olimex_pc/) |
| M5Stack Stamp-P4X (module), USB only | [boards/stamp_p4x](boards/stamp_p4x/) |

The boards marked "USB only" have no Ethernet port; the host connects over USB-NCM (see their README for the
connector). The ETH board and the Waveshare PICO-format boards carry the DAC signals on the same header positions.
The Olimex boards and the Stamp-P4X program and log over their USB-C port only with the extra settings file
`sdkconfig.board` of their folder (see their README).

![board_menucfg1](/www/board_menucfg1.png)

![board_menucfg2](/www/board_menucfg2.png)

See [docs/DAC_HAL.md](docs/DAC_HAL.md) for the structure and how to add a DAC or a board.

An n-bit DAC is wired **right-aligned** to `SD0 .. SD(n-1)` (a 10 bit DAC uses SD0..SD9, a 14 bit DAC SD0..SD13), the
same way the COHIRADIAStreamer expects it in `raw` mode, so the same boards work in both modes. **In `duc` mode only
these n pins (and the clock pin) are driven; the pins above stay free.** An 8 bit DAC uses an 8-bit bus. The I/Q input
stream always carries 14-bit samples and `width 16` (that describes the FPGA bus, not the DAC), so the DAC resolution
is not taken from the stream. `duc offset on|off` can still override the code format at runtime.

### Pin planner

To change the wiring without editing headers, use the Qt tool [tools/pinplanner](tools/pinplanner/): it shows board and
DAC, lets you wire them by drag and drop, checks the pins and generates the files for the build
(`projects/<name>/`).

![pinplaner](/www/pinplaner.png)

## DAC hardware design

For many users it may be a challenge to design and manufacture an own HAT board carrying the DAC and other optional components. Luckily there are already ready-made breakout boards available for 
* 8-bit R2R network
* 14-bit parallel DAC board with AD9744 DAC, reconstruction filter and a two stage OPA965 amplifier

By using one of those, the user only needs to take care of the right wire connections from one pin header to another. Suppliers can be found on the Internet.

Own board designs are collected per DAC in `dac/<name>/hardware/` (no design files there yet).

## Changes in v3.2

* **Pin assignment:** data lines moved off GPIO45 (SD card supply) and GPIO54 (ESP32-C6 reset): NANO `SD3` 45 -> 26
  and `SD6` 54 -> 27, both WIFI6 boards `SD15` 45 -> 46. **Existing wiring on these boards has to be changed.**
* **Pin planner:** Qt tool to wire DAC and board graphically and to create new boards and DACs
  ([tools/pinplanner](tools/pinplanner/)). menuconfig has a new entry "Custom ... directory" for board and DAC.
* **Raw mode:** starts with a bus width matching the DAC instead of always 8 bit, and logs a warning if `width` does not
  match the DAC.

## Changes in v3.1

* **DAC abstraction layer:** each DAC has its own folder below `dac/` (AD9744 14 bit, R2R ladder 8 bit and 10 bit,
  and a generic parallel DAC). It only supplies parameters (resolution, code format, latch edge, maximum clock), so
  there is no extra function call per sample. See [docs/DAC_HAL.md](docs/DAC_HAL.md).
* **Board selection:** the board headers moved from `main/` to `boards/<name>/board.h` and are selected in
  `menuconfig` -> "parlioSDR Board" instead of editing an `#include`. I/O voltage (LDO) and Ethernet PHY address are
  part of the board header now.
* **Common output stage:** `main/dac_out.c` is the only owner of the PARLIO unit, for `raw` and `duc` mode.
* **Bug fix:** in two-core DUC mode the firmware could hang in an endless loop after an underrun or a data pause.
* **USB:** the control command `ip` reports whether a USB host is active, and mDNS announces itself on USB again
  when the host comes back.
* **Configuration:** `sdkconfig.defaults` replaces the committed `sdkconfig`. When updating an existing clone, delete
  the old `sdkconfig` before building, then select board and DAC again.
* **TCP:** receive window 16384 and receive mailbox 16. With 65535 / 64, raw HF samples arrived choppy.

## Changes December 2026 (ESP32-P4 rev 3.1, Waveshare ESP32-P4-Module-DEV-KIT, 14-bit AD9744)

Tested with the COHI-Player at 1.25 MSps, medium wave (shift 1.125 MHz, N = 4, PARLIO 5 MHz).
After these changes the DUC runs without underruns and the audio quality comes close to the STEMlab.

**Hardware / pins**

* LDO channel 4 is set to 3.3 V at the start of `app_main()` (I/O voltage of GPIO39..48), configured in `board.h`.
  Before, GPIO45/46/47 only delivered 1.8 V levels.
* `boards/module_dev_kit/board.h`: `SD8` moved from GPIO45 to **GPIO48** (GPIO45 drives the gate of the SD-card power
  MOSFET, 10 kΩ to GND), `SD11` moved from GPIO54 to **GPIO26** (GPIO54 is the reset line of the ESP32-C6).
* PARLIO `sample_edge = PARLIO_SAMPLE_EDGE_POS` (raw and DUC mode): the data now change on the **falling** clock edge.
  With the default (`NEG`) the data changed exactly at the rising edge on which the AD9744 latches - setup/hold
  violations caused random bit errors that were heard as strong noise. The edge is now part of the DAC description
  (`latch_rising`). If an inverting driver sits in the clock line, select "Other parallel DAC" and switch off
  "DAC latches on the rising clock edge".

**Configuration**

* DAC resolution 14 bit (was 8 - in DUC mode only SD0..SD7 were driven).
* `sdkconfig.defaults`: PSRAM 200 MHz, flash size 16 MB, console on UART0 only (the pads of USB-Serial-JTAG share
  GPIO24/25; GPIO25 is `SD12`).
* `main.c`: the network task (`net`) runs on **core 0** (was core 1). On core 1 it only ran in the pauses of the DSP task
  (priority 10), the data arrived too late and caused underruns.
* `main.c`: reply buffer of the control port enlarged to 768 bytes (longer `duc status`).

**DSP (`sdr_dsp.c`, `sdr_dsp.h`)**

* AGC time constants are now given in seconds (`SDR_AGC_TAU_PEAK_S` 0.5 s, `SDR_AGC_TAU_GAIN_S` 2 s). Before they were
  defined per 1024 samples, so at 1.25 MSps the gain followed the AM modulation within ~40 ms (pumping).
  New field `fs` in `sdr_dsp_cfg_t`; `fs = 0` keeps the old behavior.
* FAST mode (fs >= 600 kSps): the linear ramp x(N/2) is replaced by a second half-band filter 2fs -> 4fs
  (`SDR_HB2F_K` 5 = 10 taps, Kaiser beta 6). In-band images now stay about 70 dB below the signal (before: 16..36 dB,
  stations above ~1.25 MHz were mirrored into 0.75..1.25 MHz). This filter is computed in the mixing step for each part,
  so it is split across both cores. Single-core and two-core output are bit-identical.

**DUC task (`duc.c`)**

* Two cores: each core copies its own part of a block into the PSRAM ring (split point aligned to a 64-byte cache line);
  the split is regulated per block so that both cores finish at the same time.
* `duc status` shows the load of both cores, the mixer share of core 1, the parser load and the time the DSP waits for data.
* Silence during data pauses (client connected, no data) and after the end of a stream. Before, the DMA kept replaying
  the last ring revolution (~0.5 s), which was heard as a pulsing noise.

**Protocol parser (`duc_proto.c`)**

* Fast path: aligned I/Q pairs are taken in 4-byte steps instead of byte by byte (~2.6x faster on the PC).
  Checked against the previous parser with 300 random streams (same samples, commands and counters).

## Network: LAN, link-local, mDNS and USB (December 2026)

parlioSDR can be operated like the STEMlab without any network configuration: with a router, directly at a PC or
Raspberry Pi with a LAN cable, or without a LAN cable via USB. Tested with the COHI-Player (v1.2.11) at 1.25 MSps in
DUC mode via LAN and via USB (Raspberry Pi 4), without underruns.

**LAN: DHCP and link-local address**

* lwIP AutoIP cooperates with DHCP (`CONFIG_LWIP_AUTOIP=y`, `CONFIG_LWIP_AUTOIP_TRIES=2`): if no DHCP server answers,
  parlioSDR takes a link-local address `169.254.x.x` after approx. 9 s. It is derived from the MAC address and therefore
  stays the same after a reboot. If a DHCP server appears later, its address is used.
* A task on core 0 (`ipmon`) logs every change of the address (`IPv4-Adresse: ... (DHCP)` / `(Link-Local)`).

**mDNS**

* Host name `parliosdr-XXXXXX.local` (last six hex digits of the Ethernet MAC), service `_parliosdr._tcp`, port 5000,
  TXT records `data=1234`, `ctrl=5000`, `mode=duc|raw`, `bits=14`, `dac=ad9744` (both from the selected DAC). `mode` is updated on every mode switch.
* Component `espressif/mdns` (`main/idf_component.yml`). In `sdkconfig.defaults` the predefined mDNS interfaces for WiFi STA and
  AP are switched off (`CONFIG_MDNS_PREDEF_NETIF_STA` / `_AP` not set, `CONFIG_MDNS_MAX_INTERFACES=3`); otherwise all
  slots are taken and the USB interface cannot be added.
* Search on a PC: `avahi-browse -rt _parliosdr._tcp`. The COHI-Player finds the board with `smisdr_address: auto`.

**USB (USB-NCM, alternative to Ethernet)**

* New files `main/usb_net.c` / `main/usb_net.h`, component `espressif/esp_tinyusb` 3.0.1, high-speed USB port
  (480 Mbit/s). The ESP32 appears as a USB network adapter (CDC-NCM, driver `cdc_ncm`, built into Linux and the
  Raspberry Pi OS; Windows 11 and macOS have NCM drivers as well, not tested).
* Fixed addresses: the ESP32 has **192.168.7.1/24** and gives the host **192.168.7.2** via DHCP. No router and no DNS
  server are offered, so the default route of the host stays on its LAN. Ethernet and USB can be used at the same time.
* mDNS also answers on USB, as soon as a host has enumerated the device.
* Control command `ip`: `ip 192.168.1.71 (DHCP), usb 192.168.7.1 (aktiv), name parliosdr-a1b2c3.local`
  (`aktiv` = host connected and bus active, `kein Host` = unplugged, suspended or no host; the answer is in German).
* TinyUSB task on core 0. Buffers in `sdkconfig.defaults`: NCM OUT 6 x 8192, IN 3 x 3200 bytes. `esp_tinyusb` limits the
  NTB size to 10240 bytes (a larger value is silently reset to 3200 by the build); the NTB size has little influence
  on the throughput (3200: 15.8 MiB/s, 8192: 16.7 MiB/s).
* TCP receive settings in `sdkconfig.defaults` (for LAN and USB): `CONFIG_LWIP_TCP_WND_DEFAULT=16384`,
  `CONFIG_LWIP_TCP_RECVMBOX_SIZE=16`, `CONFIG_LWIP_TCPIP_RECVMBOX_SIZE=64`, `CONFIG_LWIP_IRAM_OPTIMIZATION=y`.
  A window of 65535 with a mailbox of 64 gave more USB throughput, but raw HF samples arrived choppy.

**Boards without Ethernet** (WIFI6-DB, WIFI6, Pico, Core-DEV-KIT, Core module): USB is the only network connection.
`board.h` sets `BOARD_HAS_ETH 0`, the Ethernet driver is not started and the host name, mDNS and the control commands work
as above. On these boards the High-Speed port is a 4-pin 1.25 mm connector (module: pads 35/36), **not** a USB-C
socket; see the README of the board for wiring and power.

Hardware (Waveshare ESP32-P4-Module-DEV-KIT):

* **Remove jumper H3.** With H3 closed, the high-speed port goes to the USB hub (CH334F); with H3 open, R37 pulls
  USB_SEL high and the high-speed port goes directly to the USB-A socket **J8 (DATA2)**.
* Cable USB-A to USB-A from J8 to the host, wired 1:1 (D+ to D+, D- to D-, GND to GND), **without the 5 V wire (VBUS)**
  - both sides would otherwise feed 5 V into each other. The board keeps its own power supply.
* Works with Raspberry Pi 4 and 5 and with a PC.

Host (Raspberry Pi OS with NetworkManager): an existing link-local profile can take over the new interface `usb0`, which
then gets `169.254.x.x` instead of `192.168.7.2`. Once, add a DHCP profile for `usb0` with a higher priority:

```console
sudo nmcli connection add type ethernet ifname usb0 con-name parlioSDR-USB \
     ipv4.method auto ipv4.never-default yes ipv6.method link-local \
     connection.autoconnect-priority 50
sudo nmcli connection up parlioSDR-USB
ping -c 3 192.168.7.1
echo -n "ip" | nc -w 1 192.168.7.1 5000
```

Throughput: with a TCP window of 65535 (not the current 16384) measured approx. 16.7 MiB/s (approx. 140 Mbit/s) via USB with the Raspberry Pi 5 - more than Ethernet
(IP101, 100 Mbit/s, approx. 11 MiB/s), far below the 480 Mbit/s of the bus. The limit is the processing per network
packet in the ESP32 (approx. 12,000 packets/s), not the USB transfers. Raw mode with 16-bit words therefore works up
to **5 MSps** (9.5 MiB/s, tested with the COHI-Player, `smisdr_format: 14`, `smisdr_offset: true`); at 10 MSps
(19 MiB/s) the playback stutters - use `smisdr_format: 8` there (9.5 MiB/s). DUC mode needs 4 bytes per I/Q pair
(1.25 MSps = 4.8 MiB/s). 2.5 MSps in DUC mode did not work properly
(like with the STEMlab; most likely the live upconverter on the Raspberry Pi).

Measure the throughput (the ESP32 accepts at most its output rate, 12.5 MSps x 2 bytes = 25 MByte/s):

```console
echo -n "mode raw"  | nc -w 4 192.168.7.1 5000
echo -n "width 16"  | nc -w 1 192.168.7.1 5000
echo -n "rate 12.5" | nc -w 1 192.168.7.1 5000
timeout 20 pv -a /dev/zero | nc 192.168.7.1 1234
```

