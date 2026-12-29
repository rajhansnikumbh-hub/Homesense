// ESP32-S3 sensor node (ESP-IDF 5.x). Edit these four lines per board.
#define SSID "your-wifi"
#define PASS "your-password"
#define PHONE_IP "192.168.1.50"
#define NODE_ID "living"

#include <math.h>
#include <string.h>
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "nvs_flash.h"
#include "ping/ping_sock.h"
#include "lwip/sockets.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static volatile float total; static volatile int count, rssi;
static uint8_t ap_mac[6];

static void on_csi(void *ctx, wifi_csi_info_t *d) {
    if (memcmp(d->mac, ap_mac, 6) || d->len < 128) return;
    static float prev[64]; float amp[64], mean = 0, diff = 0;
    for (int i = 0; i < 64; i++) { amp[i] = hypotf(d->buf[2*i], d->buf[2*i+1]); mean += amp[i] / 64; }
    if (mean <= 0) return;
    for (int i = 0; i < 64; i++) { amp[i] /= mean; diff += fabsf(amp[i] - prev[i]) / 64; prev[i] = amp[i]; }
    total += diff; count++; rssi = d->rx_ctrl.rssi;
}
static void on_event(void *a, esp_event_base_t base, int32_t id, void *data) {
    if (base == WIFI_EVENT) esp_wifi_connect();   // start and reconnect
}
void app_main(void) {
    ESP_ERROR_CHECK(nvs_flash_init()); esp_netif_init(); esp_event_loop_create_default();
    esp_netif_t *net = esp_netif_create_default_wifi_sta();
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT(); ESP_ERROR_CHECK(esp_wifi_init(&init));
    esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_START, on_event, NULL);
    esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, on_event, NULL);
    wifi_config_t cfg = { .sta = { .ssid = SSID, .password = PASS } };
    esp_wifi_set_mode(WIFI_MODE_STA); esp_wifi_set_config(WIFI_IF_STA, &cfg);
    ESP_ERROR_CHECK(esp_wifi_start()); esp_wifi_set_ps(WIFI_PS_NONE);

    wifi_ap_record_t ap; while (esp_wifi_sta_get_ap_info(&ap) != ESP_OK) vTaskDelay(100);
    memcpy(ap_mac, ap.bssid, 6);
    esp_netif_ip_info_t ip; do { vTaskDelay(100); esp_netif_get_ip_info(net, &ip); } while (!ip.gw.addr);

    wifi_csi_config_t csi = { .lltf_en = true, .htltf_en = true, .stbc_htltf2_en = true,
                              .ltf_merge_en = true, .channel_filter_en = true };
    esp_wifi_set_csi_config(&csi); esp_wifi_set_csi_rx_cb(on_csi, NULL); ESP_ERROR_CHECK(esp_wifi_set_csi(true));

    // Ping the router 50 times a second so there is steady traffic to measure
    esp_ping_config_t pc = ESP_PING_DEFAULT_CONFIG();
    pc.target_addr.type = IPADDR_TYPE_V4; pc.target_addr.u_addr.ip4.addr = ip.gw.addr;
    pc.count = ESP_PING_COUNT_INFINITE; pc.interval_ms = 20;
    esp_ping_callbacks_t cb = {0}; esp_ping_handle_t ping;
    esp_ping_new_session(&pc, &cb, &ping); esp_ping_start(ping);

    int s = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in to = { .sin_family = AF_INET, .sin_port = htons(5566) };
    to.sin_addr.s_addr = inet_addr(PHONE_IP);
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(500));
        int n = count; float t = total; count = 0; total = 0;
        if (n < 5) continue;   // no data means the app shows the sensor offline
        char msg[64]; int len = snprintf(msg, sizeof msg, "%s,%.5f,%d", NODE_ID, t / n, rssi);
        sendto(s, msg, len, 0, (struct sockaddr *)&to, sizeof to);
    }
}
