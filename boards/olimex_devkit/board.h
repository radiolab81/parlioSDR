#ifndef BOARD_OLIMEX_DEVKIT_H
#define BOARD_OLIMEX_DEVKIT_H
// --- Konfiguration Olimex ESP32-P4-DevKit ---
/*
 * PARLIO 16-Bit Pin-Belegung, Daten-Bits (D0-D15):
 */
#define SD0 9
#define SD1 10
#define SD2 11
#define SD3 12
#define SD4 13
#define SD5 14
#define SD6 15
#define SD7 16

#define SD8 17
#define SD9 18
#define SD10 19
#define SD11 6
#define SD12 20
#define SD13 21
#define SD14 22
#define SD15 23

/* Steuer-Signale: (Taktet die Daten in den DAC, wenn benötigt) */
#define DAC_CLK_PIN 26
#define ADC_CLK_PIN -1
#define DATA_VALID_PIN -1

// SMI (Ethernet-PHY IP101)
#define  SMI_GPIO_MDC_NUM 31
#define  SMI_GPIO_MDIO_NUM 52

// RMII Pins (Slot 0)
#define TX_EN_NUM 49
#define TXD0_NUM 34
#define TXD1_NUM 35
#define CRS_DV_NUM 28
#define RXD0_NUM 29 
#define RXD1_NUM 30 

#define REF_CLK_NUM 50
#define PHY_RESET_NUM 51

// Board-Eigenschaften
#define BOARD_NAME "Olimex ESP32-P4-DevKit"
// I/O-Spannung GPIO39..GPIO48: LDO-Kanal und Spannung (BOARD_IO_LDO_CHAN -1 = nichts einstellen)
#define BOARD_IO_LDO_CHAN 4
#define BOARD_IO_LDO_MV   3300
// Adresse des Ethernet-PHY (IP101)
#define BOARD_ETH_PHY_ADDR 1

#endif
