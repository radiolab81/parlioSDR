#ifndef BOARD_STAMP_P4X_H
#define BOARD_STAMP_P4X_H
// --- Konfiguration M5Stack Stamp-P4X ---
/*
 * PARLIO 16-Bit Pin-Belegung, Daten-Bits (D0-D15):
 */
#define SD0 16
#define SD1 17
#define SD2 18
#define SD3 19
#define SD4 20
#define SD5 21
#define SD6 22
#define SD7 23

#define SD8 7
#define SD9 8
#define SD10 9
#define SD11 10
#define SD12 11
#define SD13 12
#define SD14 14
#define SD15 15

/* Steuer-Signale: (Taktet die Daten in den DAC, wenn benötigt) */
#define DAC_CLK_PIN 26
#define ADC_CLK_PIN -1
#define DATA_VALID_PIN -1

// Board-Eigenschaften
#define BOARD_NAME "M5Stack Stamp-P4X"
// Kein Ethernet-PHY: Netzwerk nur ueber USB-NCM (High-Speed-USB), keine RMII/SMI-Pins
#define BOARD_HAS_ETH 0
// GPIO39..GPIO48 liegen auf dem Modul fest an 3,3 V, kein LDO-Kanal noetig
#define BOARD_IO_LDO_CHAN -1
#define BOARD_IO_3V3_FIXED 1

#endif
