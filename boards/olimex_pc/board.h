#ifndef BOARD_OLIMEX_PC_H
#define BOARD_OLIMEX_PC_H
// --- Konfiguration Olimex ESP32-P4-PC ---
/*
 * PARLIO 16-Bit Pin-Belegung, Daten-Bits (D0-D15):
 */
#define SD0 14
#define SD1 15
#define SD2 16
#define SD3 17
#define SD4 18
#define SD5 19
#define SD6 20
#define SD7 32

#define SD8 33
#define SD9 46
#define SD10 47
#define SD11 48
#define SD12 27
#define SD13 2
#define SD14 4
#define SD15 5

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
#define BOARD_NAME "Olimex ESP32-P4-PC"
// High-Speed-USB ist fest mit dem USB-Hub des Boards verdrahtet (P4 = Host): kein USB-NCM, nur LAN
#define BOARD_HAS_USB 0
// I/O-Spannung GPIO39..GPIO48: LDO-Kanal und Spannung (BOARD_IO_LDO_CHAN -1 = nichts einstellen)
#define BOARD_IO_LDO_CHAN 4
#define BOARD_IO_LDO_MV   3300
// Adresse des Ethernet-PHY (IP101)
#define BOARD_ETH_PHY_ADDR 1

#endif
