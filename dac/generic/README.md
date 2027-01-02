# Other parallel DAC

Selection: `idf.py menuconfig` -> "parlioSDR DAC" -> "Other parallel DAC (set the properties below)", then set
resolution, code format and clock edge. Wire the data right-aligned to SD0..SD(n-1) and the clock to DAC_CLK.
For a DAC in permanent use, create a folder of its own (see [docs/DAC_HAL.md](../../docs/DAC_HAL.md)).

## Candidates (not all tested)
These parallel DACs look suitable for parlioSDR. **Not all of them has been tested with this project**, and the notes
are not a wiring instruction: check the data sheet of the part and the documentation of your board. Ready-made
modules are sold by various vendors; no shop is linked, as such listings change often.

| DAC | Bits | Ready-made boards | Notes |
|---|---|---|---|
| TI DAC904 (DAC902, DAC900, DAC908: 12, 10, 8 bit) | 14 | modules, see below | pinout close to the AD9744, but pins 15 to 25 differ in part |
| Analog Devices AD9708 | 8 | e.g. Alinx AN108 | AN108: 5 V supply, 3.3 V signals, 7th order low-pass; its ADC is not used |
| Analog Devices AD9767 (AD9765, AD9763: 12, 10 bit) | 2 x 14 | e.g. Alinx AN9767 | use one channel: connect both CLK1 and WRT1 to DAC_CLK |
| Analog Devices ADV7123 | 3 x 10 | VGA breakout boards | use one channel; tie BLANK high and SYNC low |

- Choose "Other parallel DAC", set the bits, "offset binary" on and "latches on the rising clock edge" on. Check
  both against your board, an inverting buffer in the data or clock path changes them.
- Wire the MSB of the DAC to SD(n-1). On a dual or triple DAC, tie the inputs of unused channels to a fixed level.
- Many cheap "VGA boards" use a resistor ladder instead of an ADV7123, check the chip before buying!

### DAC904 module "14BIT 165M DAC"
![DAC904 module 14BIT 165M DAC](dac904_module.jpg)

- 2x10 pin header, labelled on the board: D0..D13, CLK, GND, +5V
- supply 5 V; never connect the +5V pin to a 3.3 V pin or a GPIO
- output on an SMA connector
- jumpers for power-down (PD) and external reference (EXTVREF): leave open to use the chip with its internal
  reference, and compare with the documentation of your board
