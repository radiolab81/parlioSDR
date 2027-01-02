# M5Stack Stamp-P4X

Selection: `idf.py menuconfig` -> "parlioSDR Board", or see *Console and flashing*. Pin assignment: [board.h](board.h).
Documents: [StampP4X_V1.0_sche_20260624_page_01.png](StampP4X_V1.0_sche_20260624_page_01.png), [Stamp-P4X-pinmap.jpg](Stamp-P4X-pinmap.jpg); vendor page: <https://docs.m5stack.com/en/core/Stamp-P4X>

This is a stamp module: your carrier provides the connectors. The USB-C socket on the module is **not** the data port.

## Network: USB only

| Pad | Connect |
|---|---|
| 40 `USB2_HOST_DP`, 41 `USB2_HOST_DM` | **USB High-Speed to the PC** (data connection; "host" is only the vendor's net name) |
| 42 GND | GND of the same cable |
| 14 `5VIN` | optional: 5 V of the cable, through the ideal diode of the module. Never feed it to pad 39 |

`board.h` sets `BOARD_HAS_ETH 0`. There is no PHY on the module, but all RMII signals are on the top pads and the default
wiring leaves them free, so a carrier can add a PHY later (set `BOARD_HAS_ETH 1` and add the pin defines of
[boards/eth](../eth/board.h), adjusted to the pads: TX_EN 33, TXD0 41, TXD1 35, REF_CLK 32, MDIO 36, RESET 52).

## Pins

* SD0..SD7 are the adjacent pads 27..20, SD8..SD15 the adjacent pads 8..1.
* GPIO39..48 are at a fixed 3.3 V (no LDO setting needed).

## Console and flashing over USB-C

The USB-C socket is the USB-Serial/JTAG port of the ESP32-P4 (GPIO24/25); there is no USB-UART bridge. The project
defaults switch that port off, so build with the extra settings file of this board:

```
rm -f sdkconfig
idf.py -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;boards/stamp_p4x/sdkconfig.board" build flash monitor
```

[sdkconfig.board](sdkconfig.board) selects this board and adds the console on USB-C. Without it the firmware runs, but
the log appears only on UART0 (GPIO37/38) and flashing needs the BOOT button held during reset.

## Wiring

| Signal | GPIO | Module pad |
|---|---|---|
| SD0 | 16 | 27 |
| SD1 | 17 | 26 |
| SD2 | 18 | 25 |
| SD3 | 19 | 24 |
| SD4 | 20 | 23 |
| SD5 | 21 | 22 |
| SD6 | 22 | 21 |
| SD7 | 23 | 20 |
| SD8 | 7 | 8 |
| SD9 | 8 | 7 |
| SD10 | 9 | 6 |
| SD11 | 10 | 5 |
| SD12 | 11 | 4 |
| SD13 | 12 | 3 |
| SD14 | 14 | 2 |
| SD15 | 15 | 1 |
| DAC_CLK | 26 | 19 |
