/*
 * FallGuardian - ESP32 WiFi CSI Data Capture Node
 * 
 * Based on: https://github.com/StevenMHernandez/ESP32-CSI-Tool
 * 
 * This firmware:
 *  1. Connects to home WiFi (STA mode)
 *  2. Captures CSI data from WiFi frames
 *  3. Prints CSI to serial AND serves it via HTTP at http://<IP>/csi
 */

#include <stdio.h>
#include <string.h>
#include <math.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "freertos/semphr.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_netif.h"
#include "esp_http_server.h"

#include "lwip/err.h"
#include "lwip/sys.h"
#include "lwip/sockets.h"
#include "lwip/netdb.h"

// ============================================================
//  CONFIGURATION - Update these with your WiFi credentials!
// ============================================================
#define WIFI_SSID           "Uranus"
#define WIFI_PASSWORD       "12345678"
#define WIFI_CHANNEL        0       // 0 = auto
#define PACKET_RATE         100      // UDP packets per second
#define UDP_TARGET_PORT     5555
// ============================================================

static const char *TAG = "FallGuardian-CSI";

// WiFi event group
static EventGroupHandle_t s_wifi_event_group;
static const int WIFI_CONNECTED_BIT = BIT0;

// Gateway IP
static esp_netif_ip_info_t ip_info;

// CSI ring buffer — stores the latest CSI line for HTTP clients
#define CSI_BUF_SIZE 2048
static char csi_latest[CSI_BUF_SIZE];
static SemaphoreHandle_t csi_mutex;
static uint32_t csi_count = 0;

// ============================================================
//  CSI CALLBACK
// ============================================================
static void wifi_csi_callback(void *ctx, wifi_csi_info_t *data) {
    if (!data || data->len == 0) return;

    if (xSemaphoreTake(csi_mutex, pdMS_TO_TICKS(10)) != pdTRUE) return;

    wifi_csi_info_t d = data[0];
    char mac[20] = {0};
    snprintf(mac, sizeof(mac), "%02X:%02X:%02X:%02X:%02X:%02X",
            d.mac[0], d.mac[1], d.mac[2], d.mac[3], d.mac[4], d.mac[5]);

    // Build CSI line into the shared buffer
    int pos = snprintf(csi_latest, CSI_BUF_SIZE,
        "CSI_DATA,STA,%s,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%u,%d,%d,%d,%d,[",
        mac,
        d.rx_ctrl.rssi,
        d.rx_ctrl.rate,
        d.rx_ctrl.sig_mode,
        d.rx_ctrl.mcs,
        d.rx_ctrl.cwb,
        d.rx_ctrl.smoothing,
        d.rx_ctrl.not_sounding,
        d.rx_ctrl.aggregation,
        d.rx_ctrl.stbc,
        d.rx_ctrl.fec_coding,
        d.rx_ctrl.sgi,
        d.rx_ctrl.noise_floor,
        d.rx_ctrl.ampdu_cnt,
        d.rx_ctrl.channel,
        d.rx_ctrl.secondary_channel,
        d.rx_ctrl.timestamp,
        d.rx_ctrl.ant,
        d.rx_ctrl.sig_len,
        d.rx_ctrl.rx_state,
        data->len
    );

    // Append I/Q values
    int8_t *buf = data->buf;
    for (int i = 0; i < data->len && pos < CSI_BUF_SIZE - 10; i++) {
        pos += snprintf(csi_latest + pos, CSI_BUF_SIZE - pos, "%d ", buf[i]);
    }
    if (pos < CSI_BUF_SIZE - 3) {
        pos += snprintf(csi_latest + pos, CSI_BUF_SIZE - pos, "]");
    }

    csi_count++;

    // Print to serial every 10th frame to avoid flooding
    if (csi_count % 10 == 0) {
        printf("%s\n", csi_latest);
        fflush(stdout);
    }

    xSemaphoreGive(csi_mutex);
}

static void csi_init() {
    ESP_ERROR_CHECK(esp_wifi_set_csi(true));

    wifi_csi_config_t csi_config = {};
    csi_config.lltf_en           = true;
    csi_config.htltf_en          = true;
    csi_config.stbc_htltf2_en    = true;
    csi_config.ltf_merge_en      = true;
    csi_config.channel_filter_en = false;
    csi_config.manu_scale        = false;

    ESP_ERROR_CHECK(esp_wifi_set_csi_config(&csi_config));
    ESP_ERROR_CHECK(esp_wifi_set_csi_rx_cb(&wifi_csi_callback, NULL));

    printf("type,role,mac,rssi,rate,sig_mode,mcs,bandwidth,smoothing,not_sounding,"
           "aggregation,stbc,fec_coding,sgi,noise_floor,ampdu_cnt,channel,"
           "secondary_channel,local_timestamp,ant,sig_len,rx_state,len,CSI_DATA\n");
    fflush(stdout);
    ESP_LOGI(TAG, "CSI collection initialized");
}

// ============================================================
//  HTTP SERVER — serves CSI data at /csi
// ============================================================

// GET / — status page
static esp_err_t root_handler(httpd_req_t *req) {
    char resp[512];
    snprintf(resp, sizeof(resp),
        "{"
        "\"device\":\"FallGuardian CSI Node\","
        "\"ip\":\"" IPSTR "\","
        "\"ssid\":\"%s\","
        "\"csi_frames\":%lu,"
        "\"endpoints\":{"
            "\"csi_latest\":\"/csi\","
            "\"csi_stream\":\"/stream\""
        "}"
        "}",
        IP2STR(&ip_info.ip), WIFI_SSID, (unsigned long)csi_count);

    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
    return httpd_resp_send(req, resp, strlen(resp));
}

// GET /csi — latest CSI frame as JSON
static esp_err_t csi_handler(httpd_req_t *req) {
    char resp[CSI_BUF_SIZE + 128];

    if (xSemaphoreTake(csi_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        snprintf(resp, sizeof(resp),
            "{\"count\":%lu,\"data\":\"%s\"}",
            (unsigned long)csi_count, csi_latest);
        xSemaphoreGive(csi_mutex);
    } else {
        snprintf(resp, sizeof(resp), "{\"error\":\"busy\"}");
    }

    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
    return httpd_resp_send(req, resp, strlen(resp));
}

// GET /stream — SSE (Server-Sent Events) live stream
static esp_err_t stream_handler(httpd_req_t *req) {
    httpd_resp_set_type(req, "text/event-stream");
    httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");

    char event[CSI_BUF_SIZE + 64];
    uint32_t last_count = 0;

    ESP_LOGI(TAG, "SSE client connected");

    for (int i = 0; i < 30000; i++) {  // Stream for max ~10 minutes (50 updates/sec * 600)
        if (xSemaphoreTake(csi_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
            if (csi_count != last_count) {
                last_count = csi_count;
                int len = snprintf(event, sizeof(event), "data: %s\n\n", csi_latest);
                xSemaphoreGive(csi_mutex);

                esp_err_t err = httpd_resp_send_chunk(req, event, len);
                if (err != ESP_OK) {
                    ESP_LOGI(TAG, "SSE client disconnected");
                    break;
                }
            } else {
                xSemaphoreGive(csi_mutex);
            }
        }
        vTaskDelay(pdMS_TO_TICKS(20));  // ~50 updates/sec (Oscilloscope speed)
    }

    httpd_resp_send_chunk(req, NULL, 0);
    return ESP_OK;
}

static httpd_handle_t start_webserver(void) {
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.stack_size = 8192;
    config.max_uri_handlers = 4;
    config.lru_purge_enable = true;

    httpd_handle_t server = NULL;
    if (httpd_start(&server, &config) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start HTTP server");
        return NULL;
    }

    httpd_uri_t root = { .uri = "/", .method = HTTP_GET, .handler = root_handler };
    httpd_uri_t csi = { .uri = "/csi", .method = HTTP_GET, .handler = csi_handler };
    httpd_uri_t stream = { .uri = "/stream", .method = HTTP_GET, .handler = stream_handler };

    httpd_register_uri_handler(server, &root);
    httpd_register_uri_handler(server, &csi);
    httpd_register_uri_handler(server, &stream);

    ESP_LOGI(TAG, "HTTP server started on port 80");
    return server;
}

// ============================================================
//  WIFI STA
// ============================================================
static void wifi_event_handler(void *arg, esp_event_base_t event_base,
                               int32_t event_id, void *event_data) {
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGW(TAG, "WiFi disconnected. Retrying...");
        esp_wifi_connect();
        xEventGroupClearBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
        ip_info = event->ip_info;
        ESP_LOGI(TAG, "Connected! IP: " IPSTR, IP2STR(&ip_info.ip));
        ESP_LOGI(TAG, "Gateway:    " IPSTR, IP2STR(&ip_info.gw));
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
    }
}

static bool is_wifi_connected() {
    return (xEventGroupGetBits(s_wifi_event_group) & WIFI_CONNECTED_BIT) != 0;
}

static void wifi_sta_init() {
    s_wifi_event_group = xEventGroupCreate();

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL, NULL));

    wifi_config_t wifi_config = {};
    strncpy((char *)wifi_config.sta.ssid, WIFI_SSID, sizeof(wifi_config.sta.ssid));
    strncpy((char *)wifi_config.sta.password, WIFI_PASSWORD, sizeof(wifi_config.sta.password));
    if (WIFI_CHANNEL > 0) {
        wifi_config.sta.channel = WIFI_CHANNEL;
    }

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());
    esp_wifi_set_ps(WIFI_PS_NONE);

    ESP_LOGI(TAG, "WiFi STA initialized. Connecting to \"%s\"...", WIFI_SSID);
}

// ============================================================
//  TRAFFIC GENERATOR — sends pings to router to trigger CSI
// ============================================================
static void traffic_generator_task(void *pvParameters) {
    ESP_LOGI(TAG, "Traffic generator task started");

    // Wait for WiFi
    while (!is_wifi_connected()) {
        vTaskDelay(pdMS_TO_TICKS(500));
    }

    int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock < 0) {
        ESP_LOGE(TAG, "Socket creation failed: %d", errno);
        vTaskDelete(NULL);
        return;
    }

    struct sockaddr_in dest_addr = {};
    dest_addr.sin_family = AF_INET;
    dest_addr.sin_port = htons(UDP_TARGET_PORT);
    dest_addr.sin_addr.s_addr = ip_info.gw.addr;

    ESP_LOGI(TAG, "Sending UDP to gateway " IPSTR ":%d at %d pps",
             IP2STR(&ip_info.gw), UDP_TARGET_PORT, PACKET_RATE);

    const char *ping = "1";
    int delay_ms = (PACKET_RATE > 0) ? (1000 / PACKET_RATE) : 20;

    while (true) {
        if (!is_wifi_connected()) {
            ESP_LOGW(TAG, "WiFi lost, waiting...");
            while (!is_wifi_connected()) {
                vTaskDelay(pdMS_TO_TICKS(1000));
            }
            // Refresh gateway
            dest_addr.sin_addr.s_addr = ip_info.gw.addr;
        }

        sendto(sock, ping, strlen(ping), 0,
               (struct sockaddr *)&dest_addr, sizeof(dest_addr));

        vTaskDelay(pdMS_TO_TICKS(delay_ms));
    }
}

// ============================================================
//  NVS
// ============================================================
static void nvs_init() {
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
}

// ============================================================
//  MAIN
// ============================================================
extern "C" void app_main() {
    printf("\n\n");
    printf("========================================\n");
    printf("  FallGuardian - WiFi CSI Capture Node\n");
    printf("========================================\n");
    printf("  SSID:        %s\n", WIFI_SSID);
    printf("  Channel:     %s\n", WIFI_CHANNEL > 0 ? "Manual" : "Auto");
    printf("  Packet Rate: %d pps\n", PACKET_RATE);
    printf("========================================\n\n");

    csi_mutex = xSemaphoreCreateMutex();
    memset(csi_latest, 0, sizeof(csi_latest));

    nvs_init();
    wifi_sta_init();

    // Wait for WiFi
    ESP_LOGI(TAG, "Waiting for WiFi...");
    xEventGroupWaitBits(s_wifi_event_group, WIFI_CONNECTED_BIT,
                        pdFALSE, pdTRUE, pdMS_TO_TICKS(15000));

    // Start CSI
    csi_init();

    // Start HTTP server
    start_webserver();
    ESP_LOGI(TAG, "==> Open http://" IPSTR "/ for status", IP2STR(&ip_info.ip));
    ESP_LOGI(TAG, "==> Open http://" IPSTR "/csi for latest CSI frame", IP2STR(&ip_info.ip));
    ESP_LOGI(TAG, "==> Open http://" IPSTR "/stream for live SSE stream", IP2STR(&ip_info.ip));

    // Start traffic generator (bigger stack to avoid crash)
    xTaskCreatePinnedToCore(
        &traffic_generator_task,
        "traffic_gen",
        8192,       // Increased stack size
        NULL,
        5,
        NULL,
        1
    );

    ESP_LOGI(TAG, "System running! CSI data streaming...");
}