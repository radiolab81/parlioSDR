# Olimex ESP32-P4-DevKit

Selection: `idf.py menuconfig` -> "parlioSDR Board", or see *Console and flashing*. Pin assignment: [board.h](board.h).
Documents: [ESP32-P4-DevKit_Rev_F.pdf](ESP32-P4-DevKit_Rev_F.pdf), [ESP32-P4-DevKit-user-manual.pdf](ESP32-P4-DevKit-user-manual.pdf); vendor page: <https://www.olimex.com/Products/IoT/ESP32-P4/ESP32-P4-DevKit/open-source-hardware>

Schematic and manual: Olimex Ltd., open source hardware (hardware CERN-OHL-S 2.0, documentation CC BY-SA 4.0).

## Network: LAN and USB

Ethernet (IP101 PHY, same pins as the Waveshare boards) works as usual. The High-Speed USB port has **no socket**: it
is on EXT2, so USB-NCM needs a cable soldered or plugged to the header.

| EXT2 pin | Signal | USB wire |
|---|---|---|
| 19 | USB High-Speed D+ | D+ (usually green) |
| 20 | USB High-Speed D- | D- (usually white) |
| 18 | GND | GND |

Do not connect the 5 V wire. Keep the leads very short and twisted; 480 Mbit/s over header pins is untested.

**PoE (add-on POEv3) is not isolated** (warning of Olimex): never connect the board to a computer by USB while it is
powered over Ethernet. This can destroy the board and the computer.

## Pins

* GPIO2 (LED), 3 (card detect), 4/5 and 53/54 (pUEXT SPI), 7/8 (I2C) are left unused by the default wiring.
* The header strips are not fitted on the board as listed in the schematic ("NA").

## Console and flashing over USB-C

The USB-C socket is the USB-Serial/JTAG port of the ESP32-P4 (GPIO24/25); there is no USB-UART bridge. The project
defaults switch that port off, so build with the extra settings file of this board:

```
rm -f sdkconfig
idf.py -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;boards/olimex_devkit/sdkconfig.board" build flash monitor
```

[sdkconfig.board](sdkconfig.board) selects this board and adds the console on USB-C. Without it the firmware runs, but
the log appears only on UART0 (GPIO37/38) and flashing needs the BOOT button held during reset.

## Wiring

| Signal | GPIO | Header pin |
|---|---|---|
| SD0 | 9 | EXT1 10 |
| SD1 | 10 | EXT1 11 |
| SD2 | 11 | EXT1 12 |
| SD3 | 12 | EXT1 13 |
| SD4 | 13 | EXT1 14 |
| SD5 | 14 | EXT1 15 |
| SD6 | 15 | EXT1 16 |
| SD7 | 16 | EXT1 17 |
| SD8 | 17 | EXT1 18 |
| SD9 | 18 | EXT1 19 |
| SD10 | 19 | EXT1 20 |
| SD11 | 6 | EXT1 7 |
| SD12 | 20 | EXT2 13 |
| SD13 | 21 | EXT2 12 |
| SD14 | 22 | EXT2 11 |
| SD15 | 23 | EXT2 10 |
| DAC_CLK | 26 | EXT2 17 |
