/*
 * aic_ble_gatt.c — ESP32-S3 NimBLE GATT server
 *
 * 契约：ble-provisioning/PROTOCOL.md v1.0
 * 只负责 BLE 传输层：收 Write、发 Notify。Wi-Fi 扫描/连接由上层回调处理。
 */
#include "aic_ble_gatt.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "host/ble_hs.h"
#include "host/ble_gatt.h"
#include "host/ble_gap.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"
#include "esp_mac.h"
#include <string.h>

static const char *TAG = "aic_ble";

/* SN 只有一个来源：默认由 Wi-Fi STA MAC 派生（AC + 6 字节大写十六进制，14 字符），
 * 量产可由 aic_ble_gatt_set_sn() 覆盖。屏幕二维码、广播名、A1C1 读到的 SN 必须同源。 */
static char m_sn[AIC_SN_LEN + 1] = "AC0000000000";

void aic_ble_gatt_set_sn(const char *sn)
{
    if (!sn || !sn[0]) return;
    strncpy(m_sn, sn, AIC_SN_LEN);
    m_sn[AIC_SN_LEN] = '\0';
}

const char *aic_ble_gatt_sn(void)
{
    return m_sn;
}

static void derive_sn_from_mac(void)
{
    if (strcmp(m_sn, "AC0000000000") != 0) return;  /* 已被显式设置 */
    uint8_t mac[6] = { 0 };
    if (esp_read_mac(mac, ESP_MAC_WIFI_STA) != ESP_OK) return;
    snprintf(m_sn, sizeof(m_sn), "AC%02X%02X%02X%02X%02X%02X",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}

/* 16-bit UUID；BLE 规范把它们映射到 0000XXXX-0000-1000-8000-00805F9B34FB，
 * 与 PROTOCOL.md 里的 128-bit 写法等价。 */
#define AIC_UUID_DECL(name, x) \
    static const ble_uuid16_t name = BLE_UUID16_INIT(x)
AIC_UUID_DECL(uuid_svc,  AIC_BLE_SERVICE_UUID16);
AIC_UUID_DECL(uuid_info, AIC_BLE_UUID_DEVINFO);
AIC_UUID_DECL(uuid_ctrl, AIC_BLE_UUID_WIFI_CTRL);
AIC_UUID_DECL(uuid_list, AIC_BLE_UUID_WIFI_LIST);
AIC_UUID_DECL(uuid_cfg,  AIC_BLE_UUID_WIFI_CONFIG);
AIC_UUID_DECL(uuid_st,   AIC_BLE_UUID_STATUS);
AIC_UUID_DECL(uuid_bind, AIC_BLE_UUID_BINDING);
#define AIC_UUID_PTR(name) ((ble_uuid_t *)&(name))

static uint16_t m_devinfo_handle;
static uint16_t m_ctrl_handle;
static uint16_t m_list_handle;
static uint16_t m_config_handle;
static uint16_t m_status_handle;
static uint16_t m_bind_handle;
static uint16_t m_conn_handle = BLE_HS_CONN_HANDLE_NONE;
static uint8_t  m_own_addr_type = BLE_OWN_ADDR_PUBLIC;
static aic_ble_events_t m_events;
static void advertise(void);

/* 配网分包重组缓冲 */
static uint8_t m_cfg_frags[AIC_CONFIG_FRAGS][1 + 1 + AIC_FRAG_PAYLOAD];
static uint8_t m_cfg_frag_lens[AIC_CONFIG_FRAGS];
static uint8_t m_cfg_last_pkt_id = 0xFF;

/* ---------- GATT 访问回调 ---------- */
static int devinfo_read(uint16_t conn_hdl, uint16_t attr_hdl,
                        struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    (void)conn_hdl; (void)attr_hdl; (void)arg;
    if (ctxt->op != BLE_GATT_ACCESS_OP_READ_CHR) return BLE_ATT_ERR_UNLIKELY;
    uint8_t raw[19];
    aic_proto_encode_devinfo(raw, m_sn, 0x0004,
                             AIC_CAP_SCAN_2G | AIC_CAP_BLE_PROV | AIC_CAP_BINDING);
    int rc = os_mbuf_append(ctxt->om, raw, sizeof(raw));
    return rc == 0 ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
}

static int ctrl_write(uint16_t conn_hdl, uint16_t attr_hdl,
                      struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    (void)conn_hdl; (void)attr_hdl; (void)arg;
    if (ctxt->op != BLE_GATT_ACCESS_OP_WRITE_CHR) return BLE_ATT_ERR_UNLIKELY;
    uint8_t cmd = 0;
    os_mbuf_copydata(ctxt->om, 0, 1, &cmd);
    ESP_LOGI(TAG, "wifi ctrl cmd=0x%02X", cmd);
    if (cmd == 0x01 && m_events.on_scan_request) {
        m_events.on_scan_request(m_events.ctx);
    }
    return 0;
}

static int config_write(uint16_t conn_hdl, uint16_t attr_hdl,
                        struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    (void)conn_hdl; (void)attr_hdl; (void)arg;
    if (ctxt->op != BLE_GATT_ACCESS_OP_WRITE_CHR) return BLE_ATT_ERR_UNLIKELY;
    uint16_t len = OS_MBUF_PKTLEN(ctxt->om);
    if (len < 2 || len > 1 + 1 + AIC_FRAG_PAYLOAD) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;

    uint8_t tmp[1 + 1 + AIC_FRAG_PAYLOAD];
    os_mbuf_copydata(ctxt->om, 0, len, tmp);
    uint8_t seq = tmp[0];
    uint8_t total = tmp[1];
    if (total != AIC_CONFIG_FRAGS || seq >= AIC_CONFIG_FRAGS) {
        aic_ble_gatt_notify_status(AIC_ST_FAILED, AIC_ERR_CHECKSUM_MISMATCH, 0);
        return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    }

    uint8_t pkt_id = 0;
    if (seq == 0) {
        /* 从首片的 payload 里取 pkt_id（raw[0]） */
        pkt_id = tmp[2];
        if (pkt_id != m_cfg_last_pkt_id) {
            memset(m_cfg_frags, 0, sizeof(m_cfg_frags));
            memset(m_cfg_frag_lens, 0, sizeof(m_cfg_frag_lens));
            m_cfg_last_pkt_id = pkt_id;
        }
    } else if (m_cfg_last_pkt_id == 0xFF) {
        aic_ble_gatt_notify_status(AIC_ST_FAILED, AIC_ERR_CHECKSUM_MISMATCH, 0);
        return BLE_ATT_ERR_UNLIKELY;
    }

    memcpy(m_cfg_frags[seq], tmp, len);
    m_cfg_frag_lens[seq] = len;

    aic_wifi_config_t cfg;
    if (aic_proto_decode_config(m_cfg_frags, m_cfg_frag_lens, &cfg)) {
        ESP_LOGI(TAG, "config complete: ssid=%s pwd_len=%d", cfg.ssid, cfg.pwd_len);
        m_cfg_last_pkt_id = 0xFF;
        if (m_events.on_config) {
            m_events.on_config(&cfg, m_events.ctx);
        }
    }
    return 0;
}

static int bind_write(uint16_t conn_hdl, uint16_t attr_hdl,
                      struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    (void)conn_hdl; (void)attr_hdl; (void)arg;
    if (ctxt->op != BLE_GATT_ACCESS_OP_WRITE_CHR) return BLE_ATT_ERR_UNLIKELY;
    uint16_t len = OS_MBUF_PKTLEN(ctxt->om);
    if (len < 1 || len > 65) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    uint8_t buf[65];
    os_mbuf_copydata(ctxt->om, 0, len, buf);
    if (m_events.on_bind) {
        m_events.on_bind(buf + 1, len - 1, m_events.ctx);
    }
    return 0;
}

static int noop_access(uint16_t conn_hdl, uint16_t attr_hdl,
                       struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    (void)conn_hdl; (void)attr_hdl; (void)ctxt; (void)arg;
    return 0;
}

static const struct ble_gatt_svc_def gatt_svcs[] = {
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = AIC_UUID_PTR(uuid_svc),
        .characteristics = (struct ble_gatt_chr_def[]){
            {
                .uuid = AIC_UUID_PTR(uuid_info),
                .access_cb = devinfo_read,
                .flags = BLE_GATT_CHR_F_READ,
                .val_handle = &m_devinfo_handle,
            },
            {
                .uuid = AIC_UUID_PTR(uuid_ctrl),
                .access_cb = ctrl_write,
                .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_NO_RSP,
                .val_handle = &m_ctrl_handle,
            },
            {
                .uuid = AIC_UUID_PTR(uuid_list),
                .access_cb = noop_access,
                .flags = BLE_GATT_CHR_F_NOTIFY,
                .val_handle = &m_list_handle,
            },
            {
                .uuid = AIC_UUID_PTR(uuid_cfg),
                .access_cb = config_write,
                .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_NO_RSP,
                .val_handle = &m_config_handle,
            },
            {
                .uuid = AIC_UUID_PTR(uuid_st),
                .access_cb = noop_access,
                .flags = BLE_GATT_CHR_F_NOTIFY,
                .val_handle = &m_status_handle,
            },
            {
                .uuid = AIC_UUID_PTR(uuid_bind),
                .access_cb = bind_write,
                .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_NO_RSP | BLE_GATT_CHR_F_NOTIFY,
                .val_handle = &m_bind_handle,
            },
            { 0 }
        },
    },
    { 0 }
};

/* ---------- GAP / 事件 ---------- */
static int gap_event(struct ble_gap_event *event, void *arg)
{
    (void)arg;
    switch (event->type) {
        case BLE_GAP_EVENT_CONNECT:
            if (event->connect.status == 0) {
                m_conn_handle = event->connect.conn_handle;
                ESP_LOGI(TAG, "phone connected handle=%d", m_conn_handle);
            } else {
                m_conn_handle = BLE_HS_CONN_HANDLE_NONE;
                ESP_LOGW(TAG, "connect failed status=%d", event->connect.status);
                advertise();
            }
            break;
        case BLE_GAP_EVENT_DISCONNECT:
            m_conn_handle = BLE_HS_CONN_HANDLE_NONE;
            ESP_LOGI(TAG, "phone disconnected, resuming advertising");
            advertise();
            break;
        case BLE_GAP_EVENT_ADV_COMPLETE:
            ESP_LOGI(TAG, "adv complete reason=%d, resuming", event->adv_complete.reason);
            advertise();
            break;
        case BLE_GAP_EVENT_MTU:
            ESP_LOGI(TAG, "mtu updated=%d", event->mtu.value);
            break;
        default:
            break;
    }
    return 0;
}

static void advertise(void)
{
    /* 广播里必须显式带名字 + 服务 UUID，否则手机侧扫不到可用的 deviceId/名字，
     * 小程序的"静默扫描按 SN 过滤"就无从下手。 */
    struct ble_hs_adv_fields fields = { 0 };
    fields.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;

    fields.uuids16 = (ble_uuid16_t *)&uuid_svc;
    fields.num_uuids16 = 1;
    fields.uuids16_is_complete = 1;

    fields.name = (uint8_t *)m_sn;
    fields.name_len = (uint8_t)strlen(m_sn);
    fields.name_is_complete = 1;

    int rc = ble_gap_adv_set_fields(&fields);
    if (rc != 0) {
        ESP_LOGE(TAG, "adv fields failed rc=%d", rc);
        return;
    }

    struct ble_gap_adv_params adv = {
        .conn_mode = BLE_GAP_CONN_MODE_UND,
        .disc_mode = BLE_GAP_DISC_MODE_GEN,
        .itvl_min = 0x20,
        .itvl_max = 0x40,
    };
    rc = ble_gap_adv_start(m_own_addr_type, NULL, BLE_HS_FOREVER,
                           &adv, gap_event, NULL);
    if (rc != 0) {
        ESP_LOGE(TAG, "advertise failed rc=%d", rc);
    } else {
        ESP_LOGI(TAG, "advertising as %s", m_sn);
    }
}

static void on_sync(void)
{
    int rc = ble_hs_id_infer_auto(0, &m_own_addr_type);
    if (rc != 0) {
        ESP_LOGW(TAG, "ble_hs_id_infer_auto failed rc=%d, fallback public", rc);
        m_own_addr_type = BLE_OWN_ADDR_PUBLIC;
    }

    /* 尽量协商大 MTU，配网 6 片/列表分片都能少发几包；协商不成退回 23 也能跑 */
    ble_att_set_preferred_mtu(247);

    advertise();
}

static void ble_host_task(void *param)
{
    (void)param;
    nimble_port_run();
    nimble_port_freertos_deinit();
}

/* ---------- 公共 API ---------- */
esp_err_t aic_ble_gatt_init(const aic_ble_events_t *events)
{
    if (events) m_events = *events;
    derive_sn_from_mac();
    ESP_LOGI(TAG, "device sn=%s", m_sn);

    /* IDF 6.0 中 nimble_port_init() 内部已完成 HCI 初始化，禁止再提前手调 esp_nimble_hci_init() */
    esp_err_t rc = nimble_port_init();
    if (rc != ESP_OK) {
        ESP_LOGE(TAG, "nimble_port_init failed: %s (int_free=%u)",
                 esp_err_to_name(rc), (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
        return rc;
    }

    ble_svc_gap_init();
    ble_svc_gatt_init();

    int grc = ble_gatts_count_cfg(gatt_svcs);
    if (grc != 0) {
        ESP_LOGE(TAG, "ble_gatts_count_cfg failed rc=%d", grc);
        return ESP_FAIL;
    }
    grc = ble_gatts_add_svcs(gatt_svcs);
    if (grc != 0) {
        ESP_LOGE(TAG, "ble_gatts_add_svcs failed rc=%d", grc);
        return ESP_FAIL;
    }
    grc = ble_svc_gap_device_name_set(m_sn);
    if (grc != 0) {
        ESP_LOGW(TAG, "ble_svc_gap_device_name_set rc=%d", grc);
    }

    ble_hs_cfg.sync_cb = on_sync;

    nimble_port_freertos_init(ble_host_task);
    return ESP_OK;
}

static void notify(uint16_t handle, const uint8_t *data, size_t len)
{
    if (m_conn_handle == BLE_HS_CONN_HANDLE_NONE) return;
    struct os_mbuf *om = ble_hs_mbuf_from_flat(data, len);
    if (!om) return;
    int rc = ble_gatts_notify_custom(m_conn_handle, handle, om);
    if (rc != 0) ESP_LOGW(TAG, "notify failed rc=%d", rc);
}

void aic_ble_gatt_notify_ap_list(const aic_ap_entry_t *aps, int count)
{
    uint8_t buf[8][3 + AIC_AP_PER_FRAG * AIC_AP_ENTRY_LEN];
    uint8_t lens[8];
    int n = aic_proto_encode_ap_frags(aps, count, buf, lens);
    for (int i = 0; i < n; ++i) {
        notify(m_list_handle, buf[i], lens[i]);
    }
}

void aic_ble_gatt_notify_status(aic_prov_state_t state,
                                aic_prov_error_t err, uint8_t progress)
{
    uint8_t raw[3];
    aic_proto_encode_status(raw, state, err, progress);
    notify(m_status_handle, raw, sizeof(raw));
}

void aic_ble_gatt_notify_bind_result(uint8_t result, aic_prov_error_t err)
{
    uint8_t raw[2] = { result, (uint8_t)err };
    notify(m_bind_handle, raw, sizeof(raw));
}

bool aic_ble_gatt_client_connected(void)
{
    return m_conn_handle != BLE_HS_CONN_HANDLE_NONE;
}
