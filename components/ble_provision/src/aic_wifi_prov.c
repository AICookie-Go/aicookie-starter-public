/*
 * aic_wifi_prov.c — Wi-Fi 扫描 / 连接 / 状态回推
 *
 * 注意：BLE 回调运行在 NimBLE host 任务里，本模块的入口函数都不阻塞
 * （esp_wifi_scan_start(..., false) / esp_wifi_connect 都是立即返回）。
 */
#include "aic_wifi_prov.h"
#include "aic_ble_gatt.h"

#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "esp_timer.h"
#include "nvs.h"

#include <string.h>
#include <stdlib.h>

static const char *TAG = "aic_wifi";

#define AIC_AP_MAX        16     /* 一次最多下发 16 个 AP（4 个/片 → 4 片） */
#define AIC_CONNECT_TO_MS 20000  /* 连接超时 20s */

static bool s_inited;
static bool s_scanning;
static bool s_connecting;
static bool s_connected;
static bool s_has_creds;
static bool s_auto_reconn;
static char s_ssid[AIC_SSID_MAX + 1] = "";
static char s_ip[16] = "0.0.0.0";
static esp_timer_handle_t s_to_timer;
static esp_timer_handle_t s_reconn_timer;

/* ---------- 小工具 ---------- */

/* SSID 里有没有控制字符（乱码标记，不阻断选网） */
static bool ssid_has_garbage(const uint8_t *s, uint8_t len)
{
    for (uint8_t i = 0; i < len; ++i) {
        if (s[i] < 0x20 || s[i] == 0x7F) return true;
    }
    return false;
}

/* ESP-IDF authmode → 协议 auth（bit0-6：0=open 1=WPA/WPA2 2=WPA3） */
static uint8_t map_auth(wifi_auth_mode_t m)
{
    switch (m) {
        case WIFI_AUTH_OPEN:            return 0;
        case WIFI_AUTH_WPA3_PSK:        return 2;
        case WIFI_AUTH_WEP:
        case WIFI_AUTH_WPA_PSK:
        case WIFI_AUTH_WPA2_PSK:
        case WIFI_AUTH_WPA_WPA2_PSK:
        case WIFI_AUTH_ENTERPRISE:
        case WIFI_AUTH_WPA2_WPA3_PSK:
        default:                        return 1;
    }
}

/* 断线原因 → 协议错误码 */
static aic_prov_error_t map_reason(uint8_t reason)
{
    switch (reason) {
        case WIFI_REASON_NO_AP_FOUND:
        case WIFI_REASON_ASSOC_FAIL:
            return AIC_ERR_AP_NOT_FOUND;
        case WIFI_REASON_AUTH_FAIL:
        case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
        case WIFI_REASON_HANDSHAKE_TIMEOUT:
        case WIFI_REASON_MIC_FAILURE:
        case WIFI_REASON_AUTH_EXPIRE:
            return AIC_ERR_WRONG_PASSWORD;
        case WIFI_REASON_DISASSOC_DUE_TO_INACTIVITY:
            return AIC_ERR_CONNECT_TIMEOUT;
        default:
            return AIC_ERR_DHCP_FAIL;
    }
}

/* 保存到 NVS（玩法只读，Launcher 负责写） */
static void save_credentials(const aic_wifi_config_t *cfg)
{
    nvs_handle_t h;
    if (nvs_open("aicfg", NVS_READWRITE, &h) != ESP_OK) return;

    uint8_t blob[1 + AIC_SSID_MAX + 1 + AIC_PWD_MAX];
    size_t n = 0;
    blob[n++] = cfg->ssid_len;
    memcpy(blob + n, cfg->ssid, cfg->ssid_len); n += cfg->ssid_len;
    blob[n++] = cfg->pwd_len;
    memcpy(blob + n, cfg->password, cfg->pwd_len); n += cfg->pwd_len;

    esp_err_t rc = nvs_set_blob(h, "wifi", blob, n);
    if (rc == ESP_OK) rc = nvs_commit(h);
    nvs_close(h);
    s_has_creds = (rc == ESP_OK);
    memcpy(s_ssid, cfg->ssid, cfg->ssid_len);
    s_ssid[cfg->ssid_len] = '\0';
    ESP_LOGI(TAG, "credentials saved rc=%d", rc);
}

static void reconn_cb(void *arg)
{
    (void)arg;
    if (!s_inited || s_connected || s_connecting || s_scanning || !s_auto_reconn) return;
    ESP_LOGI(TAG, "auto-reconnecting wifi ssid=%s", s_ssid);
    esp_wifi_connect();
}

static void schedule_reconnect(uint32_t delay_ms)
{
    if (!s_auto_reconn) return;
    if (!s_reconn_timer) {
        const esp_timer_create_args_t args = {
            .callback = reconn_cb,
            .name = "aic_wifi_reconn",
        };
        if (esp_timer_create(&args, &s_reconn_timer) != ESP_OK) return;
    }
    esp_timer_stop(s_reconn_timer);
    esp_timer_start_once(s_reconn_timer, (uint64_t)delay_ms * 1000ULL);
}

/* ---------- 连接超时 ---------- */
static void timeout_cb(void *arg)
{
    (void)arg;
    if (!s_connecting) return;
    s_connecting = false;
    ESP_LOGW(TAG, "connect timeout");
    aic_ble_gatt_notify_status(AIC_ST_FAILED, AIC_ERR_CONNECT_TIMEOUT, 0);
}

static void timer_start(void)
{
    if (!s_to_timer) {
        const esp_timer_create_args_t args = {
            .callback = timeout_cb,
            .name = "aic_conn_to",
        };
        if (esp_timer_create(&args, &s_to_timer) != ESP_OK) return;
    }
    esp_timer_stop(s_to_timer);
    esp_timer_start_once(s_to_timer, AIC_CONNECT_TO_MS * 1000ULL);
}

static void timer_stop(void)
{
    if (s_to_timer) esp_timer_stop(s_to_timer);
}

/* ---------- 扫描结果上报 ---------- */
static void report_scan_result(void)
{
    uint16_t num = 0;
    if (esp_wifi_scan_get_ap_num(&num) != ESP_OK || num == 0) {
        ESP_LOGW(TAG, "scan done, 0 ap");
        aic_ble_gatt_notify_status(AIC_ST_SCAN_DONE, AIC_ERR_NO_2G_FOUND, 0);
        return;
    }

    wifi_ap_record_t *recs = calloc(num, sizeof(wifi_ap_record_t));
    if (!recs) {
        aic_ble_gatt_notify_status(AIC_ST_FAILED, AIC_ERR_SCAN_TIMEOUT, 0);
        return;
    }
    if (esp_wifi_scan_get_ap_records(&num, recs) != ESP_OK) {
        free(recs);
        aic_ble_gatt_notify_status(AIC_ST_FAILED, AIC_ERR_SCAN_TIMEOUT, 0);
        return;
    }

    aic_ap_entry_t aps[AIC_AP_MAX];
    int n = 0;
    for (int i = 0; i < (int)num; ++i) {
        uint8_t slen = recs[i].ssid[0] ? (uint8_t)strnlen((const char *)recs[i].ssid, 32) : 0;
        if (slen == 0) continue;                      /* 隐藏网络 */
        if (recs[i].primary > 13) continue;           /* 只要 2.4G */
        if (slen > AIC_SSID_MAX) continue;            /* 协议上限 30 字节 */

        /* 同 SSID 去重，留最强的 */
        int dup = -1;
        for (int k = 0; k < n; ++k) {
            if (aps[k].ssid_len == slen && memcmp(aps[k].ssid, recs[i].ssid, slen) == 0) {
                dup = k; break;
            }
        }
        if (dup >= 0) {
            if (recs[i].rssi <= aps[dup].rssi) continue;
        } else {
            if (n >= AIC_AP_MAX) continue;
            dup = n++;
        }

        aic_ap_entry_t *e = &aps[dup];
        memset(e, 0, sizeof(*e));
        memcpy(e->ssid, recs[i].ssid, slen);
        e->ssid_len = slen;
        e->rssi = recs[i].rssi;
        e->auth = map_auth(recs[i].authmode);
        e->channel = recs[i].primary;
        e->flags = ssid_has_garbage(recs[i].ssid, slen) ? 0x01 : 0x00;
        if (e->flags) e->auth |= 0x80;  /* 线格式：bit7 表示乱码 */
    }

    /* 按信号强度降序 */
    for (int i = 1; i < n; ++i) {
        aic_ap_entry_t tmp = aps[i];
        int j = i - 1;
        while (j >= 0 && aps[j].rssi < tmp.rssi) { aps[j + 1] = aps[j]; --j; }
        aps[j + 1] = tmp;
    }

    ESP_LOGI(TAG, "scan done, %d usable ap (of %d)", n, num);
    free(recs);

    if (n == 0) {
        aic_ble_gatt_notify_status(AIC_ST_SCAN_DONE, AIC_ERR_NO_2G_FOUND, 0);
        return;
    }
    aic_ble_gatt_notify_ap_list(aps, n);
    aic_ble_gatt_notify_status(AIC_ST_SCAN_DONE, AIC_ERR_NONE, 0);
}

/* ---------- 事件处理 ---------- */
static void wifi_event(void *arg, esp_event_base_t base,
                       int32_t id, void *data)
{
    (void)arg; (void)base;

    switch (id) {
    case WIFI_EVENT_SCAN_DONE:
        s_scanning = false;
        report_scan_result();
        break;

    case WIFI_EVENT_STA_CONNECTED:
        ESP_LOGI(TAG, "sta connected, waiting ip");
        aic_ble_gatt_notify_status(AIC_ST_CONNECTING, AIC_ERR_NONE, 60);
        break;

    case WIFI_EVENT_STA_DISCONNECTED: {
        wifi_event_sta_disconnected_t *d = (wifi_event_sta_disconnected_t *)data;
        s_connected = false;
        snprintf(s_ip, sizeof(s_ip), "0.0.0.0");
        if (s_connecting) {
            s_connecting = false;
            timer_stop();
            aic_prov_error_t err = map_reason(d->reason);
            ESP_LOGW(TAG, "connect failed reason=%d → err=0x%02X", d->reason, err);
            aic_ble_gatt_notify_status(AIC_ST_FAILED, err, 0);
        } else {
            ESP_LOGW(TAG, "sta lost reason=%d, schedule reconnect", d->reason);
            schedule_reconnect(5000);
        }
        break;
    }

    default:
        break;
    }
}

static void ip_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg; (void)base;
    if (id != IP_EVENT_STA_GOT_IP) return;

    ip_event_got_ip_t *ev = (ip_event_got_ip_t *)data;
    snprintf(s_ip, sizeof(s_ip), IPSTR, IP2STR(&ev->ip_info.ip));
    s_connecting = false;
    s_connected = true;
    timer_stop();
    ESP_LOGI(TAG, "got ip %s", s_ip);
    aic_ble_gatt_notify_status(AIC_ST_SUCCESS, AIC_ERR_NONE, AIC_PROV_PROGRESS_DONE);
}

/* ---------- 公共 API ---------- */
void aic_wifi_prov_init(void)
{
    if (s_inited) return;
    s_inited = true;

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    /* 凭据由本模块写 NVS，不让 Wi-Fi 驱动自己存一份 */
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));

    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event, NULL, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        IP_EVENT, IP_EVENT_STA_GOT_IP, ip_event, NULL, NULL));

    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_LOGI(TAG, "wifi sta ready");
}

void aic_wifi_prov_request_scan(void)
{
    if (!s_inited) aic_wifi_prov_init();
    if (s_scanning || s_connecting) {
        ESP_LOGW(TAG, "scan ignored (busy)");
        return;
    }
    s_scanning = true;
    aic_ble_gatt_notify_status(AIC_ST_SCANNING, AIC_ERR_NONE, 0);

    wifi_scan_config_t sc = { 0 };
    sc.show_hidden = false;
    esp_err_t rc = esp_wifi_scan_start(&sc, false);
    if (rc != ESP_OK) {
        s_scanning = false;
        ESP_LOGE(TAG, "scan start failed rc=%d", rc);
        aic_ble_gatt_notify_status(AIC_ST_FAILED, AIC_ERR_SCAN_TIMEOUT, 0);
    }
}

void aic_wifi_prov_apply(const aic_wifi_config_t *cfg)
{
    if (!s_inited) aic_wifi_prov_init();
    if (!cfg) return;

    /* 本地再校验一次（手机侧也应校验，这是第二道） */
    if (cfg->ssid_len == 0 || cfg->ssid_len > AIC_SSID_MAX) {
        aic_ble_gatt_notify_status(AIC_ST_FAILED, AIC_ERR_SSID_TOO_LONG, 0);
        return;
    }
    if (cfg->pwd_len > AIC_PWD_MAX) {
        aic_ble_gatt_notify_status(AIC_ST_FAILED, AIC_ERR_PASSWORD_INVALID, 0);
        return;
    }

    if (s_scanning) {
        esp_wifi_scan_stop();
        s_scanning = false;
    }

    wifi_config_t wc = { 0 };
    memcpy(wc.sta.ssid, cfg->ssid, cfg->ssid_len);
    memcpy(wc.sta.password, cfg->password, cfg->pwd_len);
    wc.sta.threshold.authmode = (cfg->pwd_len == 0) ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA2_PSK;
    wc.sta.pmf_cfg.capable = true;

    ESP_LOGI(TAG, "apply ssid=%s pwd_len=%d", cfg->ssid, cfg->pwd_len);

    esp_err_t rc = esp_wifi_set_config(WIFI_IF_STA, &wc);
    if (rc != ESP_OK) {
        ESP_LOGE(TAG, "set_config failed rc=%d", rc);
        aic_ble_gatt_notify_status(AIC_ST_FAILED, AIC_ERR_PASSWORD_INVALID, 0);
        return;
    }

    save_credentials(cfg);
    s_auto_reconn = true;

    if (s_connected) esp_wifi_disconnect();
    s_connecting = true;
    aic_ble_gatt_notify_status(AIC_ST_CONNECTING, AIC_ERR_NONE, 10);
    timer_start();

    rc = esp_wifi_connect();
    if (rc != ESP_OK && rc != ESP_ERR_WIFI_CONN) {
        s_connecting = false;
        timer_stop();
        ESP_LOGE(TAG, "connect failed rc=%d", rc);
        aic_ble_gatt_notify_status(AIC_ST_FAILED, AIC_ERR_CONNECT_TIMEOUT, 0);
    }
}

bool aic_wifi_prov_autoconnect(void)
{
    if (!s_inited) aic_wifi_prov_init();
    nvs_handle_t h;
    if (nvs_open("aicfg", NVS_READONLY, &h) != ESP_OK) return false;

    uint8_t blob[1 + AIC_SSID_MAX + 1 + AIC_PWD_MAX];
    size_t len = sizeof(blob);
    esp_err_t rc = nvs_get_blob(h, "wifi", blob, &len);
    nvs_close(h);
    if (rc != ESP_OK || len < 2) return false;

    uint8_t slen = blob[0];
    if (slen == 0 || slen > AIC_SSID_MAX || (size_t)(1 + slen + 1) > len) return false;
    uint8_t plen = blob[1 + slen];
    if (plen > AIC_PWD_MAX || (size_t)(2 + slen + plen) > len) return false;

    wifi_config_t wc = { 0 };
    memcpy(wc.sta.ssid, blob + 1, slen);
    memcpy(wc.sta.password, blob + 2 + slen, plen);
    wc.sta.threshold.authmode = (plen == 0) ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA2_PSK;
    wc.sta.pmf_cfg.capable = true;

    memcpy(s_ssid, blob + 1, slen);
    s_ssid[slen] = '\0';
    s_has_creds = true;
    s_auto_reconn = true;

    if (esp_wifi_set_config(WIFI_IF_STA, &wc) == ESP_OK) {
        ESP_LOGI(TAG, "autoconnect saved ssid=%s", s_ssid);
        esp_wifi_connect();
        return true;
    }
    return false;
}

void aic_wifi_prov_clear(void)
{
    s_auto_reconn = false;
    s_has_creds = false;
    s_ssid[0] = '\0';
    if (s_reconn_timer) esp_timer_stop(s_reconn_timer);
    nvs_handle_t h;
    if (nvs_open("aicfg", NVS_READWRITE, &h) == ESP_OK) {
        nvs_erase_key(h, "wifi");
        nvs_commit(h);
        nvs_close(h);
    }
    if (s_inited) {
        esp_wifi_disconnect();
    }
}

bool aic_wifi_prov_connected(void)
{
    return s_connected;
}

bool aic_wifi_prov_has_creds(void)
{
    return s_has_creds;
}

const char *aic_wifi_prov_ssid(void)
{
    return s_ssid;
}

const char *aic_wifi_prov_ip(void)
{
    return s_ip;
}
