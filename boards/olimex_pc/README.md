# Olimex ESP32-P4-PC

Selection: `idf.py menuconfig` -> "parlioSDR Board", or see *Console and flashing*. Pin assignment: [board.h](board.h).
Documents: [ESP32-P4-PC_Rev_C.pdf](ESP32-P4-PC_Rev_C.pdf), [ESP32-P4-PC-user-manual.pdf](ESP32-P4-PC-user-manual.pdf); vendor page: <https://www.olimex.com/Products/IoT/ESP32-P4/ESP32-P4-PC/open-source-hardware>

Schematic and manual: Olimex Ltd., open source hardware (hardware CERN-OHL-S 2.0, documentation CC BY-SA 4.0).

## Network: LAN only

Ethernet (IP101 PHY, same pins as the Waveshare boards) is the **only** connection for parlioSDR. The High-Speed USB
port of the ESP32-P4 is wired to the on-board USB hub (the P4 is the host for the four USB-A sockets), so it cannot act
as a network device. `board.h` sets `BOARD_HAS_USB 0` and the firmware does not start USB-NCM. The Full-Speed port on
GPIO26/27 is far too slow for sample data.

**PoE (add-on POEv3) is not isolated** (warning of Olimex): never connect the board to a computer by USB while it is
powered over Ethernet. This can destroy the board and the computer.

## Pins

* Up to 14 bit the default wiring uses only EXT1; SD14 and SD15 (16 bit) are on the UEXT connector.
* SD13 (GPIO2) also drives the user LED.
* EXT1 has **only one GND pin** (3). Keep the leads to the DAC short and also connect GND of UEXT1 (pin 2).
* GPIO36 has a 10k pull-up and is left unused.

## Console and flashing over USB-C

The USB-C socket is the USB-Serial/JTAG port of the ESP32-P4 (GPIO24/25); there is no USB-UART bridge. The project
defaults switch that port off, so build with the extra settings file of this board:

```
rm -f sdkconfig
idf.py -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;boards/olimex_pc/sdkconfig.board" build flash monitor
```

[sdkconfig.board](sdkconfig.board) selects this board and adds the console on USB-C. Without it the firmware runs, but
the log appears only on UART0 (GPIO37/38) and flashing needs the BOOT button held during reset.

## Wiring

| Signal | GPIO | Header pin |
|---|---|---|
| SD0 | 14 | EXT1 8 |
| SD1 | 15 | EXT1 9 |
| SD2 | 16 | EXT1 10 |
| SD3 | 17 | EXT1 11 |
| SD4 | 18 | EXT1 12 |
| SD5 | 19 | EXT1 13 |
| SD6 | 20 | EXT1 14 |
| SD7 | 32 | EXT1 15 |
| SD8 | 33 | EXT1 16 |
| SD9 | 46 | EXT1 18 |
| SD10 | 47 | EXT1 19 |
| SD11 | 48 | EXT1 20 |
| SD12 | 27 | EXT1 6 |
| SD13 | 2 | EXT1 7 |
| SD14 | 4 | UEXT1 9 |
| SD15 | 5 | UEXT1 10 |
| DAC_CLK | 26 | EXT1 4 |
