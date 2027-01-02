# AD9744, 14 bit

Selection: `idf.py menuconfig` -> "parlioSDR DAC" -> "AD9744, 14 bit".

## Wiring (Waveshare ESP32-P4-Module-DEV-KIT)
Other boards: see the README in the respective folder below [boards/](../../boards/).

| Signal | GPIO | DAC |
|---|---|---|
| SD0 | 0 | D0 (LSB) |
| SD1 | 1 | D1 |
| SD2 | 2 | D2 |
| SD3 | 3 | D3 |
| SD4 | 4 | D4 |
| SD5 | 5 | D5 |
| SD6 | 6 | D6 |
| SD7 | 20 | D7 |
| SD8 | 48 | D8 |
| SD9 | 27 | D9 |
| SD10 | 46 | D10 |
| SD11 | 26 | D11 |
| SD12 | 25 | D12 |
| SD13 | 32 | D13 (MSB) |
| DAC_CLK | 21 | CLOCK |

GPIO39..48 are on LDO channel 4; the firmware sets it to 3.3 V.

## Notes
Offset (straight) binary; the DAC latches on the rising edge of DAC_CLK. The output circuitry depends on the board used.

## TxDAC family
The AD9744 has smaller pin-compatible relatives. The MSB is on the same pin for all of them; the lower
resolution parts leave the lowest data pins unconnected.

| Part | Bits | Packages | Unused data pins (SOIC/TSSOP) |
|---|---|---|---|
| AD9744 | 14 | SOIC-28, TSSOP-28, LFCSP-32 | none |
| AD9742 | 12 | SOIC-28, TSSOP-28, LFCSP-32 | the lowest two (pins 13, 14) |
| AD9740 | 10 | SOIC-28, TSSOP-28, LFCSP-32 | the lowest four (pins 11 to 14) |
| AD9748 | 8 | LFCSP-32 only | - |

- **AD9742 or AD9740 fitted on an AD9744 layout:** keep "AD9744, 14 bit" in menuconfig. The chip ignores the
  lower lines. **Do not select 12 or 10 bit here:** the firmware would put its MSB on SD11 or SD9, while the
  MSB of the chip stays on SD13, and the output signal would be unusable.
- **Own board wired right-aligned** (SD0 to the LSB of the chip): select "Other parallel DAC" with 8, 10 or 12 bit,
  or use "Custom DAC directory" with your own folder below `dac/`.


## Boards with an AD9744
Connect D0..D13 and CLOCK of the board to DAC_CLK and SD0..SD13 as listed above, and connect the grounds.
Pin numbers, supply and output differ between the boards.

### Ready-made module "DAC_AD9744_V1.0"
![AD9744 module DAC_AD9744_V1.0](ad9744_module.jpg)

Sold by various online marketplace vendors, search for "AD9744 14 bit DAC module". It has been reported to work
well with parlioSDR. No vendor is linked here, as such listings change often, and board revisions may differ.

- 2x10 pin header, labelled on the board: D0..D13, CLK, NC, GND, +5V
- supply 5 V (screw terminal or the +5V header pins). Never connect the +5V pins to a 3.3 V pin or a GPIO
- output on an SMA connector, with filter and amplifier stage on the board and a potentiometer for the gain

### AD9744 Ersatz Eval Board Rev. A (open hardware files)
KiCad project, schematic, BOM, Gerbers and user guide by DarkArtLabs:
[our fork](https://github.com/radiolab81/AD9744-Ersatz-Eval-Board-Rev.-A),
[original](https://github.com/DarkArtLabs/AD9744-Ersatz-Eval-Board-Rev.-A).
Not tested with parlioSDR yet.

| J1 pin | Signal | J1 pin | Signal |
|---|---|---|---|
| 1 | CLK | 2 | D13 |
| 3 | D12 | 4 | D11 |
| 5 | D10 | 6 | D9 |
| 7 | D8 | 8 | D7 |
| 9 | D6 | 10 | D5 |
| 11 | D4 | 12 | D3 |
| 13 | D2 | 14 | D1 |
| 15 | D0 | 16 | 3.3 V |
| 17 | GND | 18 | GND |

- **JP1 (data format):** parlioSDR needs straight binary, that is MODE to GND (JP1 pins 2-3). The AD9744 data
  sheet defines MODE = DCOM as straight binary and DVDD as two's complement; the schematic note and user guide
  of the board state the opposite. Check the jumper against the schematic, not against the position names.
- **JP2:** leave open, the clock comes from J1.
- **JP3:** closed, the whole board is supplied with 3.3 V through J1 pin 16; open, the analog part needs its own
  3.3 V at J4.
- **Output:** 50 ohm through a transformer (T2-1T), so no DC and a lower limit of about 70 kHz. There is no
  reconstruction filter on the board, add a low-pass behind the SMA connector.

## Own board designs
Design files made for this project go to [hardware/](hardware/).
