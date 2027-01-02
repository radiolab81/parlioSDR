# DAC HAL

## Structure
| Layer | Location | knows |
|---|---|---|
| Board | `boards/<name>/board.h` | GPIOs, I/O voltage, PHY address |
| DAC | `dac/<name>/` | resolution, code format, clock edge, maximum clock |
| Output | `main/dac_out.c` | PARLIO unit, clock selection; for raw and DUC mode |

`dac_out` has one owner at a time (raw or DUC). `dac_out_close()` only acts for the owner, so that on a mode switch
one mode does not tear down the output of the other.

The HAL only supplies parameters (`dac_desc_t` in `dac/dac.h`); there is no function call per sample.

## Adding a DAC
1. Folder `dac/<name>/` with `dac_<name>.c`, `README.md` and `hardware/`.
2. Entry in `choice PARLIOSDR_DAC_TYPE` in `main/Kconfig.projbuild`.
3. Branch in `main/CMakeLists.txt`.

## Adding a board
1. Folder `boards/<name>/` with `board.h` and `README.md`. A board without Ethernet PHY sets `BOARD_HAS_ETH 0`
   and needs no RMII/SMI defines; the network then runs over USB only. A board whose High-Speed USB port is used
   otherwise sets `BOARD_HAS_USB 0` (LAN only).
2. Entry in `choice PARLIOSDR_BOARD` in `main/Kconfig.projbuild`.
3. Branch in `main/CMakeLists.txt`.

## Without editing Kconfig and CMake
[tools/pinplanner](../tools/pinplanner/) creates boards and DACs that are selected by directory
(`PARLIOSDR_BOARD_CUSTOM` / `PARLIOSDR_BOARD_DIR`, `PARLIOSDR_DAC_CUSTOM` / `PARLIOSDR_DAC_DIR`).

## Open items
- Left-aligned wiring (`lsb_pos`): all current DACs are right-aligned.
- `init` / power-down hooks: none of the current DACs needs them.
- Two-channel and serial DACs: need an output stage of their own.
