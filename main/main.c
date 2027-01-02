// Board-Auswahl: idf.py menuconfig -> "parlioSDR Board" (Ordner boards/)
#include "board.h"
#ifndef BOARD_HAS_ETH
#define BOARD_HAS_ETH 1          // 0 in board.h: Board ohne Ethernet-PHY, Netzwerk nur ueber USB
#endif
#ifndef BOARD_HAS_USB
#define BOARD_HAS_USB 1          // 0 in board.h: High-Speed-USB anderweitig belegt, Netzwerk nur ueber LAN
#endif

// DAC-Auswahl: idf.py menuconfig -> "parlioSDR DAC" (Ordner dac/)
#include "dac.h"
#include "dac_out.h"



#include <stdio.h>
#include <string.h>
#include <stdlib.h>

// ESP System & FreeRTOS
#include "esp_log.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_netif_net_stack.h"   // esp_netif_get_netif_impl(): Zugriff auf die lwIP-Schnittstelle
#include "lwip/netif.h"            // aktuelle IPv4-Adresse direkt aus lwIP (auch bei AutoIP/Link-Local)
#include "esp_system.h"
#include "esp_mac.h"
#include "mdns.h"
#include "usb_net.h"             // USB-NCM am High-Speed-USB-Port                  // Komponente espressif/mdns (main/idf_component.yml)
#include "esp_heap_caps.h"
#include "esp_cache.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"

// Ethernet Standard
#include "esp_eth.h"
#include "esp_eth_mac.h"
#include "esp_eth_phy.h"
#include "esp_eth_phy_ip101.h" 

// Hardware Treiber
#include "driver/gpio.h"
#include "esp_ldo_regulator.h"   // I/O-Spannung der GPIOs (siehe board.h)
#include "lwip/sockets.h"

// Software-DUC (Erweiterung, siehe duc.h): Ersatz des FPGA im I/Q-Betrieb
#include "duc.h"

#define DATA_PORT 1234
#define CTRL_PORT 5000
#define BUFFER_SIZE (8 * 1024 * 1024) // 8 MB Ringbuffer für HF-Stream

#define TAG "PARLIOSDR"

#define CACHE_ALIGN 64
#define ALIGN_UP(size, align) (((size) + (align) - 1) & ~((align) - 1))
#define ALIGN_DOWN(addr, align) ((addr) & ~((align) - 1))

uint8_t *buffer_a = NULL;             
SemaphoreHandle_t config_mutex;
size_t write_ptr = 0;

// Globale Variablen für den aktuellen Status
float current_rate = 5.0f;
int current_width = 8;

// --- ETHERNET ---

static esp_netif_t *s_eth_netif = NULL;
static char s_hostname[24] = "parliosdr";   // "parliosdr-XXXXXX" (letzte 6 Hex-Stellen der Ethernet-MAC)
static volatile bool s_mdns_ok = false;

// Aktuelle IPv4-Adresse der Ethernet-Schnittstelle und ihre Herkunft.
// Direkt aus lwIP gelesen: eine per AutoIP (RFC 3927) gewaehlte Link-Local-Adresse meldet esp_netif
// nicht zuverlaessig als IP_EVENT_ETH_GOT_IP.
static uint32_t eth_ipv4(const char **src) {
    struct netif *n = s_eth_netif ? (struct netif *)esp_netif_get_netif_impl(s_eth_netif) : NULL;
    uint32_t ip = (n && netif_is_up(n)) ? ip4_addr_get_u32(netif_ip4_addr(n)) : 0;
    if (src) {
        if (ip == 0)                                      *src = "keine";
        else if ((ntohl(ip) & 0xFFFF0000u) == 0xA9FE0000u) *src = "Link-Local";   // 169.254.0.0/16
        else                                              *src = "DHCP";
    }
    return ip;
}

// Meldet jeden Wechsel der Adresse im Log (DHCP <-> Link-Local) und gibt ihn an mDNS weiter.
// mDNS reagiert von sich aus nur auf IP_EVENT_ETH_GOT_IP, das bei einer AutoIP-Adresse ausbleiben kann.
static void ipmon_task(void *pv) {
    uint32_t last = 0xFFFFFFFFu, announced = 0;
    for (;;) {
        const char *src;
        uint32_t ip = eth_ipv4(&src);
        if (s_eth_netif && ip != last) {
            esp_ip4_addr_t a = { .addr = ip };
            ESP_LOGI(TAG, "IPv4-Adresse: " IPSTR " (%s)", IP2STR(&a), src);
            last = ip;
        }
        if (s_mdns_ok && ip != 0 && ip != announced) {
            mdns_netif_action(s_eth_netif, MDNS_EVENT_ENABLE_IP4 | MDNS_EVENT_ANNOUNCE_IP4);
            announced = ip;
        }
        // USB-NCM: mDNS auf der USB-Schnittstelle einschalten, sobald der Host sie aktiviert hat
        static bool usb_announced = false;
        if (!usb_net_host_up()) usb_announced = false;      // nach erneutem Anstecken wieder bekannt geben
        else if (s_mdns_ok && !usb_announced && usb_net_netif()) {
            usb_announced = true;
            // Freier mDNS-Platz noetig: CONFIG_MDNS_MAX_INTERFACES minus vordefinierte Schnittstellen
            // (sdkconfig: WLAN-STA/AP-Vorgaben aus, es gibt kein WLAN). Sonst ESP_ERR_NO_MEM.
            esp_err_t me = mdns_register_netif(usb_net_netif());
            if (me != ESP_OK && me != ESP_ERR_INVALID_STATE) {
                ESP_LOGE(TAG, "mDNS ueber USB nicht moeglich: mdns_register_netif %s "
                              "(CONFIG_MDNS_MAX_INTERFACES / MDNS_PREDEF_NETIF_* pruefen)", esp_err_to_name(me));
            } else {
                mdns_netif_action(usb_net_netif(), MDNS_EVENT_ENABLE_IP4 | MDNS_EVENT_ANNOUNCE_IP4);
                ESP_LOGI(TAG, "USB-Verbindung aktiv (ESP " USB_NET_IP "), mDNS auch ueber USB");
            }
        }
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

#if BOARD_HAS_ETH
static void got_ip_event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data) {
    ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
    ESP_LOGI(TAG, "Ethernet OK! IP: " IPSTR, IP2STR(&event->ip_info.ip));
}

static void init_ethernet(void) {
    esp_netif_config_t netif_cfg = ESP_NETIF_DEFAULT_ETH();
    esp_netif_t *eth_netif = esp_netif_new(&netif_cfg);
    s_eth_netif = eth_netif;
    esp_netif_set_hostname(eth_netif, s_hostname);
    // AutoIP (CONFIG_LWIP_AUTOIP): Antwortet kein DHCP-Server, waehlt lwIP selbst eine Adresse aus
    // 169.254.0.0/16 (aus der MAC abgeleitet, also bei jedem Start dieselbe). Der DHCP-Client laeuft weiter;
    // meldet sich spaeter ein DHCP-Server, wechselt die Schnittstelle auf dessen Adresse.

    eth_esp32_emac_config_t esp32_emac_config = ETH_ESP32_EMAC_DEFAULT_CONFIG();
    esp32_emac_config.interface = EMAC_DATA_INTERFACE_RMII;

    // SMI Pins für Rev 1.3
    esp32_emac_config.smi_gpio.mdc_num = SMI_GPIO_MDC_NUM;
    esp32_emac_config.smi_gpio.mdio_num = SMI_GPIO_MDIO_NUM;

    // RMII Pins (Slot 0)
    esp32_emac_config.emac_dataif_gpio.rmii.tx_en_num = TX_EN_NUM;
    esp32_emac_config.emac_dataif_gpio.rmii.txd0_num = TXD0_NUM;
    esp32_emac_config.emac_dataif_gpio.rmii.txd1_num = TXD1_NUM;
    esp32_emac_config.emac_dataif_gpio.rmii.crs_dv_num = CRS_DV_NUM;
    esp32_emac_config.emac_dataif_gpio.rmii.rxd0_num = RXD0_NUM; 
    esp32_emac_config.emac_dataif_gpio.rmii.rxd1_num = RXD1_NUM; 

    // Clock
    esp32_emac_config.clock_config.rmii.clock_mode = EMAC_CLK_EXT_IN;
    esp32_emac_config.clock_config.rmii.clock_gpio = REF_CLK_NUM;
    
    eth_mac_config_t mac_config = ETH_MAC_DEFAULT_CONFIG();
    esp_eth_mac_t *mac = esp_eth_mac_new_esp32(&esp32_emac_config, &mac_config);

    eth_phy_config_t phy_config = ETH_PHY_DEFAULT_CONFIG();
    phy_config.phy_addr = BOARD_ETH_PHY_ADDR;
    phy_config.reset_gpio_num = PHY_RESET_NUM; 
    
    esp_eth_phy_t *phy = esp_eth_phy_new_ip101(&phy_config);

    esp_eth_config_t eth_config = ETH_DEFAULT_CONFIG(mac, phy);
    esp_eth_handle_t eth_handle = NULL;
    
    ESP_ERROR_CHECK(esp_eth_driver_install(&eth_config, &eth_handle));
    ESP_ERROR_CHECK(esp_netif_attach(eth_netif, esp_eth_new_netif_glue(eth_handle)));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_ETH_GOT_IP, &got_ip_event_handler, NULL));
    ESP_ERROR_CHECK(esp_eth_start(eth_handle));
}
#endif // BOARD_HAS_ETH

static void init_network(void) {
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    // Geraetename wie beim STEMlab ("rp-XXXXXX"): parliosdr-XXXXXX aus den letzten 3 Bytes der Ethernet-MAC.
    // Er dient als mDNS-Name (parliosdr-XXXXXX.local) und wird dem DHCP-Server als Hostname gemeldet.
    uint8_t eth_mac[6] = {0};
    if (esp_read_mac(eth_mac, ESP_MAC_ETH) == ESP_OK)
        snprintf(s_hostname, sizeof(s_hostname), "parliosdr-%02x%02x%02x", eth_mac[3], eth_mac[4], eth_mac[5]);
#if BOARD_HAS_ETH
    init_ethernet();
#else
    ESP_LOGI(TAG, "Board ohne Ethernet: Netzwerk nur ueber USB (%s)", USB_NET_IP);
#endif
    // auch ohne Ethernet noetig: ipmon_task gibt mDNS auf der USB-Schnittstelle bekannt
    xTaskCreatePinnedToCore(ipmon_task, "ipmon", 3072, NULL, 1, NULL, 0);
}

// --- PARLIO ---

/* BEGIN PARLIO-BLOCK */

// --- PARLIO-TAKTAUSWAHL ---------------------------------------------------------
// Der Ausgangstakt des PARLIO-TX entsteht durch Teilung des Quelltakts. Der Teiler
// hat einen ganzzahligen Anteil von maximal 256 (assert in _parlio_ll_tx_set_clock_div,
// parlio_ll.h: clk_div->integer <= PARLIO_LL_RX_MAX_CLK_INT_DIV). Mit PLL_F160M (160 MHz)
// sind deshalb nur Raten ab ca. 0.625 MSPS moeglich (gemessen: 0.7 laeuft, 0.6 -> assert).
// Darum wird die Quelle je nach Rate gewaehlt:
//   1. PLL_F160M wie bisher, solange der Teiler <= PARLIO_MAX_DIV ist
//      (alle bisher funktionierenden Raten bleiben unveraendert)
//   2. sonst XTAL (40 MHz): Teiler bis 255 -> Raten ab ca. 0.157 MSPS
// Die Bus-Raten des COHI-Players im I/Q-Modus (2 x Samplerate): 0.5 / 1.0 / 2.5 MSPS
// teilen 40 MHz ganzzahlig (Teiler 80 / 40 / 16).
static uint32_t parlio_msps_to_hz(float msps) {
    return (uint32_t)((double)msps * 1000000.0 + 0.5);
}

// Letzte Einstellung, mit der die Hardware nachweislich lief (Rueckfall bei Fehlern)
static float last_good_rate = 0.0f;
static int   last_good_width = 0;

// Baut die TX-Einheit mit den angegebenen Werten neu auf. Gibt einen Fehlercode zurueck
// statt abzubrechen. Wird eine ungueltige Rate erkannt, bevor die laufende Einheit
// angefasst wird, laeuft die bisherige Einstellung unveraendert weiter.
// Aufruf nur mit gehaltenem config_mutex.
static esp_err_t parlio_apply(float msps, int width) {
    // Umrechnung von Mega-Samples in Hertz und Pruefung der Rate - VOR dem Abbau
    uint32_t freq_hz = parlio_msps_to_hz(msps);
    if (!dac_out_plan_clock(freq_hz, NULL)) {
        ESP_LOGE(TAG, "Rate %.3f MSPS nicht erzeugbar (erlaubt: %.3f ... %.1f MSPS)",
                 msps, dac_out_min_hz() / 1e6, dac_out_max_hz() / 1e6);
        return ESP_ERR_INVALID_ARG;
    }

    const int bus = width == 16 ? 16 : 8;            // Fallback: 8 Bit
    esp_err_t err = dac_out_open(DAC_OUT_RAW, freq_hz, bus, bus, BUFFER_SIZE);
    if (err != ESP_OK) return err;

    // Starte permanenten Hardware-Loop
    err = dac_out_start(DAC_OUT_RAW, buffer_a, BUFFER_SIZE, 0);
    if (err != ESP_OK) dac_out_close(DAC_OUT_RAW);
    return err;
}

void update_parlio_settings(float msps, int width) {
    xSemaphoreTake(config_mutex, portMAX_DELAY);

    esp_err_t err = parlio_apply(msps, width);
    if (err == ESP_OK) {
        last_good_rate = msps;
        last_good_width = width;
    } else if (last_good_width == 0) {
        // Allererster Start fehlgeschlagen: es gibt nichts, worauf man zurueckfallen koennte
        ESP_ERROR_CHECK(err);
    } else {
        ESP_LOGE(TAG, "PARLIO %.3f MSPS / %d Bit fehlgeschlagen (%s) - behalte %.3f MSPS / %d Bit",
                 msps, width, esp_err_to_name(err), last_good_rate, last_good_width);
        // Soll-Werte wieder an den tatsaechlichen Zustand angleichen
        current_rate = last_good_rate;
        current_width = last_good_width;
        if (!dac_out_is_open(DAC_OUT_RAW)) {
            // Die laufende Einheit war schon abgebaut -> letzte funktionierende Einstellung wiederherstellen
            ESP_ERROR_CHECK(parlio_apply(last_good_rate, last_good_width));
        }
    }

    xSemaphoreGive(config_mutex);
}

/* END PARLIO-BLOCK */


/* BEGIN SOFTWARE-DUC-BLOCK ----------------------------------------------------------
 * Erweiterung: zwei Betriebsarten fuer den Datenport 1234.
 *
 *   SDR_MODE_RAW  (Standard) : unveraendertes bisheriges Verhalten. Der TCP-Strom (fertige
 *                              HF-Samples oder I/Q fuer einen FPGA) geht 1:1 in buffer_a, der
 *                              Hardware-Loop laeuft wie gehabt. Kein Zeichen davon wurde geaendert.
 *   SDR_MODE_DUC             : der ESP32 uebernimmt die Rolle des FPGA. Er erwartet den I/Q-Strom
 *                              der I/Q-Engine des COHIRADIAStreamer (In-Band-Befehle 'S'/'R'),
 *                              mischt per Software hoch (duc.c) und treibt PARLIO selbst.
 *
 * Umschalten zur Laufzeit ueber den Steuerport 5000 ("mode duc" / "mode raw"), alle anderen
 * Befehle ("rate", "width") verhalten sich im Modus raw exakt wie vorher.
 * Beide Betriebsarten nutzen dieselbe PARLIO-Einheit (der P4 hat nur eine TX-Einheit) und
 * denselben PSRAM-Puffer; beim Umschalten wird die jeweils andere Seite sauber abgebaut.
 * Standardmodus beim Booten per Build-Flag aenderbar: -DPARLIOSDR_DEFAULT_MODE=SDR_MODE_DUC
 */
typedef enum { SDR_MODE_RAW = 0, SDR_MODE_DUC = 1 } sdr_mode_t;

#ifndef PARLIOSDR_DEFAULT_MODE
#define PARLIOSDR_DEFAULT_MODE SDR_MODE_RAW
#endif

// Wird nur vom Control-Task (und einmalig in app_main) geschrieben, vom Network-Task gelesen.
static volatile sdr_mode_t g_mode = PARLIOSDR_DEFAULT_MODE;

// --- mDNS / Zeroconf -------------------------------------------------------------
// Anmeldung analog zum STEMlab, aber mit eigenem Diensttyp, damit die STEMlab-Suche des COHI-Players
// (Dienst _http._tcp, Name rp-...) das Board nicht als STEMlab behandelt:
//   Hostname  parliosdr-XXXXXX.local
//   Dienst    parliosdr-XXXXXX._parliosdr._tcp.local, Port 5000 (Steuerport)
//   TXT       data=1234 ctrl=5000 mode=duc|raw bits=<DAC-Bits> dac=<Name>
#define MDNS_SERVICE "_parliosdr"
#define MDNS_PROTO   "_tcp"

static void mdns_start(void) {
    esp_err_t err = mdns_init();
    if (err != ESP_OK) { ESP_LOGE(TAG, "mdns_init: %s", esp_err_to_name(err)); return; }
    mdns_hostname_set(s_hostname);
    mdns_instance_name_set(s_hostname);
    char bits[4];
    snprintf(bits, sizeof(bits), "%d", dac.bits);
    char data[8], ctrl[8];
    snprintf(data, sizeof(data), "%d", DATA_PORT);
    snprintf(ctrl, sizeof(ctrl), "%d", CTRL_PORT);
    mdns_txt_item_t txt[] = {
        { "data", data },
        { "ctrl", ctrl },
        { "mode", g_mode == SDR_MODE_DUC ? "duc" : "raw" },
        { "bits", bits },
        { "dac",  dac.name },
    };
    err = mdns_service_add(s_hostname, MDNS_SERVICE, MDNS_PROTO, CTRL_PORT, txt, sizeof(txt) / sizeof(txt[0]));
    if (err != ESP_OK) { ESP_LOGE(TAG, "mdns_service_add: %s", esp_err_to_name(err)); return; }
    // Ethernet-Schnittstelle bei mDNS anmelden (ist sie schon als Standard-Schnittstelle bekannt, meldet
    // die Funktion nur "bereits vorhanden"). ipmon_task loest die Bekanntgabe der Adresse aus.
    if (s_eth_netif) mdns_register_netif(s_eth_netif);
    s_mdns_ok = true;
    ESP_LOGI(TAG, "mDNS: %s.local, Dienst %s.%s Port %d", s_hostname, MDNS_SERVICE, MDNS_PROTO, CTRL_PORT);
}

static void mdns_update_mode(void) {
    if (s_mdns_ok)
        mdns_service_txt_item_set(MDNS_SERVICE, MDNS_PROTO, "mode", g_mode == SDR_MODE_DUC ? "duc" : "raw");
}

// Aktuelle Daten-Verbindung, damit der Control-Task sie bei einem Moduswechsel per shutdown()
// beenden kann (recv() im Network-Task kehrt dann mit 0 zurueck). Der Mutex verhindert, dass
// ein bereits geschlossener (und evtl. wiederverwendeter) Deskriptor angefasst wird.
static int g_data_client = -1;
static SemaphoreHandle_t g_client_mutex = NULL;

static void publish_data_client(int fd) {
    xSemaphoreTake(g_client_mutex, portMAX_DELAY);
    g_data_client = fd;
    xSemaphoreGive(g_client_mutex);
}

// Deskriptor zurueckziehen und schliessen (ersetzt das direkte close(client) des Network-Tasks)
static void unpublish_and_close_data_client(int fd) {
    xSemaphoreTake(g_client_mutex, portMAX_DELAY);
    g_data_client = -1;
    close(fd);
    xSemaphoreGive(g_client_mutex);
}

static void kick_data_client(void) {
    xSemaphoreTake(g_client_mutex, portMAX_DELAY);
    if (g_data_client >= 0) shutdown(g_data_client, SHUT_RDWR);
    xSemaphoreGive(g_client_mutex);
}

// Raw-Ausgang abbauen (PARLIO-Einheit freigeben), z.B. beim Wechsel nach DUC.
// Der Zustand (current_rate/current_width, last_good_*) bleibt erhalten, damit der Rueckwechsel
// mit update_parlio_settings() exakt die vorherige Einstellung wiederherstellt.
static void raw_output_stop(void) {
    xSemaphoreTake(config_mutex, portMAX_DELAY);
    dac_out_close(DAC_OUT_RAW);
    xSemaphoreGive(config_mutex);
}

// Nur vom Control-Task aufrufen.
static void sdr_set_mode(sdr_mode_t m) {
    if (m == g_mode) return;

    if (m == SDR_MODE_DUC) {
        ESP_LOGI(TAG, "Modus -> DUC (Software-Hochmischer)");
        g_mode = SDR_MODE_DUC;
        duc_set_enabled(true);
        kick_data_client();            // laufende Raw-Verbindung beenden (Network-Task raeumt auf)
        raw_output_stop();             // PARLIO-Einheit fuer den DUC freigeben
        mdns_update_mode();
    } else {
        ESP_LOGI(TAG, "Modus -> RAW (Durchreichen)");
        g_mode = SDR_MODE_RAW;
        duc_set_enabled(false);        // DUC-Sitzung bricht ab
        kick_data_client();
        if (!duc_wait_idle(3000)) ESP_LOGW(TAG, "DUC-Sitzung beendet sich nicht - fahre trotzdem fort");
        duc_release_output();
        update_parlio_settings(current_rate, current_width);   // bisheriges Verhalten wiederherstellen
        mdns_update_mode();
    }
}

// Erweiterte Steuerbefehle. Rueckgabe true = Befehl wurde hier vollstaendig behandelt.
// Im Modus raw wird fuer "rate"/"width" bewusst false geliefert -> der unveraenderte Altcode laeuft.
static bool ext_command(int client, const char *cmd) {
    char reply[768] = "";   // duc status braucht ca. 500 Zeichen
    bool handled = false;

    if (strncmp(cmd, "mode", 4) == 0) {
        handled = true;
        const char *arg = cmd + 4;
        while (*arg == ' ' || *arg == '\t') arg++;
        if (strncmp(arg, "duc", 3) == 0)      { sdr_set_mode(SDR_MODE_DUC); }
        else if (strncmp(arg, "raw", 3) == 0) { sdr_set_mode(SDR_MODE_RAW); }
        snprintf(reply, sizeof(reply), "mode %s\n", g_mode == SDR_MODE_DUC ? "duc" : "raw");
    } else if (strncmp(cmd, "duc", 3) == 0) {
        handled = true;
        duc_command(cmd, reply, sizeof(reply));
    } else if (g_mode == SDR_MODE_DUC) {
        // Klassische Befehle im DUC-Modus: der DUC bestimmt PARLIO-Takt und Breite selbst.
        if (strncmp(cmd, "rate ", 5) == 0) {
            handled = true;
            float val = atof(cmd + 5);
            duc_set_bus_rate_hint(val);   // = 2*fs; nur Rueckfall, falls kein 'R' im Strom kommt
            ESP_LOGI(TAG, "DUC-Modus: rate %.3f MSPS (Busrate) als Hinweis gemerkt - PARLIO-Takt folgt aus der Samplerate", val);
            snprintf(reply, sizeof(reply), "ok (duc: Hinweis, Takt wird aus fs abgeleitet)\n");
        } else if (strncmp(cmd, "width ", 6) == 0) {
            handled = true;
            ESP_LOGI(TAG, "DUC-Modus: 'width' des Streamers (Busbreite) ignoriert - DAC-Breite ist fest (menuconfig)");
            snprintf(reply, sizeof(reply), "ok (duc: ignoriert, DAC-Breite fest, siehe menuconfig)\n");
        }
    }

    if (handled && reply[0]) send(client, reply, strlen(reply), 0);
    return handled;
}

/* END SOFTWARE-DUC-BLOCK */


// --- TASKS ---

// Control Task für Plaintext-Befehle via Port 5000
void control_task(void *pv) {
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in addr = { .sin_family = AF_INET, .sin_addr.s_addr = INADDR_ANY, .sin_port = htons(CTRL_PORT) };
    
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    bind(server_fd, (struct sockaddr *)&addr, sizeof(addr));
    listen(server_fd, 5);

    ESP_LOGI(TAG, "Control-Server lauscht auf Port %d", CTRL_PORT);

    while (1) {
        int client = accept(server_fd, NULL, NULL);
        if (client < 0) continue;

        char cmd[64] = {0};
        int len = recv(client, cmd, sizeof(cmd) - 1, 0);
        
        if (len > 0) {
            cmd[len] = '\0'; // String terminieren
            bool changed = false;

            // "ip": aktuelle IPv4-Adresse und Herkunft (DHCP / Link-Local)
            if (strncmp(cmd, "ip", 2) == 0 && (cmd[2] == '\0' || cmd[2] == '\n' || cmd[2] == '\r' || cmd[2] == ' ')) {
                const char *src;
                esp_ip4_addr_t a = { .addr = eth_ipv4(&src) };
                char r[160];
                int rn = snprintf(r, sizeof(r), "ip " IPSTR " (%s), usb %s (%s), name %s.local\n",
                                  IP2STR(&a), src, USB_NET_IP,
                                  usb_net_host_up() ? "aktiv" : "kein Host", s_hostname);
                send(client, r, rn, 0);
                close(client);
                continue;
            }

            // Erweiterung: "mode ...", "duc ..." sowie "rate"/"width" im DUC-Modus.
            // Im Modus raw liefert ext_command() false -> der Code unten laeuft unveraendert.
            if (ext_command(client, cmd)) {
                close(client);
                continue;
            }

            if (strncmp(cmd, "rate ", 5) == 0) {
                float val = atof(cmd + 5);
                // Plausibilitaetspruefung: Die Rate muss mit PLL_F160M oder XTAL erzeugbar sein,
                // sonst bricht der PARLIO-Treiber ab (assert im Taktteiler).
                if (val > 0.1f && dac_out_plan_clock(parlio_msps_to_hz(val), NULL)) {
                    current_rate = val;
                    changed = true;
                } else {
                    ESP_LOGW(TAG, "rate %.3f MSPS nicht moeglich (erlaubt: %.3f ... %.1f MSPS) - ignoriert",
                             val, dac_out_min_hz() / 1e6, dac_out_max_hz() / 1e6);
                }
            } else if (strncmp(cmd, "width ", 6) == 0) {
                int w = atoi(cmd + 6);
                if (w == 8 || w == 16) {
                    current_width = w;
                    changed = true;
                    // Nur ein Hinweis, der Befehl gilt trotzdem: ein FPGA braucht z.B. immer 16 Bit
                    if (w != (dac.bits > 8 ? 16 : 8))
                        ESP_LOGW(TAG, "raw: width %d passt nicht zum DAC (%s, %d Bit), Daten gehen 1:1 an den Bus. "
                                      "I/Q-Strom ohne FPGA: \"mode duc\"; fertige HF-Samples: DAC-Breite im Client pruefen",
                                 w, dac.name, dac.bits);
                }
            }

            // Wenn sich Parameter geändert haben, PARLIO aktualisieren
            if (changed) {
                if (current_width != 8) current_width = 16;
                
                ESP_LOGI(TAG, "Control Befehl empfangen, rekonfiguriere PARLIO...");
                if (current_rate * current_width == 80.0) {
                   ESP_LOGI(TAG, "Grenzbereich 100 MBit Ethernet...");
                } 
                if (current_rate * current_width > 80.0) {
                   ESP_LOGI(TAG, "nur mit Gigabit-Ethernet PHY...");
                } 
                update_parlio_settings(current_rate, current_width);
            }
        }
        close(client);
    }
}

void network_task(void *pv) {
    int s = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in addr = { .sin_family = AF_INET, .sin_port = htons(DATA_PORT), .sin_addr.s_addr = INADDR_ANY };
    bind(s, (struct sockaddr *)&addr, sizeof(addr));
    listen(s, 1);

    while (1) {
        ESP_LOGI(TAG, "Warte auf TCP Daten-Verbindung (Port %d)...", DATA_PORT);
        int client = accept(s, NULL, NULL);
        if (client < 0) continue;

        // --- Erweiterung: Software-DUC statt Durchreichen ---------------------------
        // Im Modus DUC wird die Verbindung vollstaendig von duc.c bedient (I/Q-Strom auswerten,
        // hochmischen, PARLIO treiben). Der Raw-Code darunter wird dann nicht durchlaufen und
        // beruehrt buffer_a nicht. Der Deskriptor wird veroeffentlicht, damit ein Moduswechsel
        // die Verbindung per shutdown() beenden kann; nach dem Veroeffentlichen wird der Modus
        // noch einmal geprueft (Wechsel zwischen accept() und publish).
        publish_data_client(client);
        if (g_mode == SDR_MODE_DUC) {
            duc_serve_client(client);
            unpublish_and_close_data_client(client);
            continue;
        }
        // ----------------------------------------------------------------------------

        ESP_LOGI(TAG, "Daten-Client verbunden. Stream beginnt...");

        while (1) {
            size_t space_left = BUFFER_SIZE - write_ptr;
            // Erzwinge gerade Anzahl für späteres 16-Bit Upgrade
            size_t to_read = (space_left > 65536) ? 65536 : space_left;

            // Universelles Alignment: Erzwinge immer ein Vielfaches von 4 Byte.
            // Ersetzt das alte #ifdef DAC_16BIT_MODE und ist sicher für 8-Bit, 16-Bit etc.
            to_read &= ~3; 
    
            int n = recv(client, buffer_a + write_ptr, to_read, 0);
            if (n <= 0) break; // Client hat die Verbindung getrennt
            // Erweiterung: wurde inzwischen auf DUC umgeschaltet, gehoert buffer_a dem DUC -> Daten nicht mehr schreiben
            if (g_mode != SDR_MODE_RAW) break;

            // Cache-Sync für die neuen Daten
            uintptr_t sync_addr = ALIGN_DOWN((uintptr_t)(buffer_a + write_ptr), CACHE_ALIGN);
            size_t sync_size = ALIGN_UP((uintptr_t)(buffer_a + write_ptr + n) - sync_addr, CACHE_ALIGN);
            esp_cache_msync((void *)sync_addr, sync_size, ESP_CACHE_MSYNC_FLAG_DIR_C2M);

            write_ptr += n;
            if (write_ptr >= BUFFER_SIZE) write_ptr = 0;
        }

        // --- DISCONNECT HANDLING: DEN CQ-PAPAGEI STUMMSCHALTEN ---
        unpublish_and_close_data_client(client);   // (frueher: close(client)); zusaetzlich Deskriptor zurueckziehen
        ESP_LOGW(TAG, "Client getrennt. Leere Ringbuffer...");
        // 1. Gesamten Puffer im RAM nullen
        memset(buffer_a, 0, BUFFER_SIZE);
        
        // 2. Den Cache für den gesamten Puffer in den PSRAM pushen, 
        // damit der DMA die Nullen auch wirklich sieht!
        esp_cache_msync(buffer_a, BUFFER_SIZE, ESP_CACHE_MSYNC_FLAG_DIR_C2M);
        
        // 3. Schreib-Pointer zurücksetzen für den nächsten Client
        write_ptr = 0;
    }
}

void app_main(void) {
    ESP_LOGI(TAG, "Board: %s", BOARD_NAME);
#if BOARD_IO_LDO_CHAN >= 0
    // I/O-Spannung laut Board-Header setzen (GPIO39..GPIO48 haben sonst 1,8 V, zu wenig fuer einen
    // 3,3-V-DAC). Muss vor der PARLIO-Initialisierung passieren. Der Handle bleibt bewusst bestehen,
    // damit der LDO dauerhaft an bleibt.
    static esp_ldo_channel_handle_t ldo_io = NULL;
    esp_ldo_channel_config_t ldo_io_cfg = { .chan_id = BOARD_IO_LDO_CHAN, .voltage_mv = BOARD_IO_LDO_MV };
    ESP_ERROR_CHECK(esp_ldo_acquire_channel(&ldo_io_cfg, &ldo_io));
#endif

    ESP_ERROR_CHECK(nvs_flash_init());

    // 1. PSRAM Ringbuffer allokieren
    buffer_a = heap_caps_aligned_alloc(64, BUFFER_SIZE, MALLOC_CAP_DMA | MALLOC_CAP_SPIRAM);
    memset(buffer_a, 0, BUFFER_SIZE);
    esp_cache_msync(buffer_a, BUFFER_SIZE, ESP_CACHE_MSYNC_FLAG_DIR_C2M);

    config_mutex = xSemaphoreCreateMutex();
    g_client_mutex = xSemaphoreCreateMutex();   // Erweiterung (Moduswechsel, siehe SOFTWARE-DUC-BLOCK)

    // Erweiterung: Software-DUC vorbereiten (reserviert keinen Speicher, nutzt buffer_a als Ring)
    static const int duc_pins[16] = { SD0, SD1, SD2, SD3, SD4, SD5, SD6, SD7,
                                      SD8, SD9, SD10, SD11, SD12, SD13, SD14, SD15 };
    ESP_ERROR_CHECK(dac_out_init(duc_pins, DAC_CLK_PIN, ADC_CLK_PIN));
    ESP_LOGI(TAG, "DAC: %s, %d Bit", dac.name, dac.bits);
    current_width = dac.bits > 8 ? 16 : 8;   // Startwert im Raw-Modus passend zum DAC, per "width" aenderbar
    const duc_hw_t duc_hw = { .dac = &dac, .ring_mem = buffer_a, .ring_mem_bytes = BUFFER_SIZE };
    ESP_ERROR_CHECK(duc_init(&duc_hw));

    // 2. Netzwerk & Parlio initialisieren
    init_network();
    mdns_start();
#if BOARD_HAS_USB
    if (usb_net_start() != ESP_OK)
        ESP_LOGW(TAG, "USB-NCM nicht verfuegbar - %s", BOARD_HAS_ETH ? "nur LAN" : "kein Netzwerk!");
#else
    ESP_LOGI(TAG, "Board ohne USB-Device-Port: Netzwerk nur ueber LAN");
#endif
    if (g_mode == SDR_MODE_RAW) {
        update_parlio_settings(current_rate, current_width);   // Standard: wie bisher
    } else {
        duc_set_enabled(true);                                  // Boot direkt im DUC-Modus (Build-Flag)
    }

    // 3. Network Task (Schreibt von Port 1234 direkt in den laufenden DMA-Ring)
    // Core 0: Im DUC-Modus rechnet dsp_task (Prio 10) auf Core 1. Laege der Empfang ebenfalls dort,
    // liefe er nur in den Rechenpausen des DSP und die Daten kaemen zu spaet (Underruns).
    // Auf Core 0 laeuft er parallel; der Mischer-Worker (Prio 11) unterbricht ihn nur kurz.
    xTaskCreatePinnedToCore(network_task, "net", 8192, NULL, 5, NULL, 0);
    
    // 4. Control Task (Lauscht auf Befehle via Port 5000)
    xTaskCreatePinnedToCore(control_task, "ctrl", 4096, NULL, 4, NULL, 0);
}
