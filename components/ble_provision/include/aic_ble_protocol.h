/*
 * aic_ble_protocol.h — AICookie BLE 配网协议编解码（平台无关，纯 C）
 *
 * 契约见 ble-provisioning/PROTOCOL.md v1.0。
 * 本文件不依赖 ESP-IDF / 杰理 SDK，可在主机上编译做单元测试。
 */
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define AIC_BLE_SERVICE_UUID16   0xA1C0
#define AIC_BLE_UUID_DEVINFO     0xA1C1
#define AIC_BLE_UUID_WIFI_CTRL   0xA1C2
#define AIC_BLE_UUID_WIFI_LIST   0xA1C3
#define AIC_BLE_UUID_WIFI_CONFIG 0xA1C4
#define AIC_BLE_UUID_STATUS      0xA1C5
#define AIC_BLE_UUID_BINDING     0xA1C6

#define AIC_SN_LEN        16
#define AIC_SSID_MAX      30
#define AIC_PWD_MAX       64
#define AIC_AP_ENTRY_LEN  34
#define AIC_AP_PER_FRAG   4
#define AIC_CONFIG_LEN    98   /* 1+1+30+1+64+1 = 98 */
#define AIC_FRAG_PAYLOAD  18   /* MTU 23 扣 3 字节头 = 20，留 2 字节余量 */
#define AIC_CONFIG_FRAGS  6    /* ceil(98/18) */

#define AIC_PROV_PROGRESS_DONE 100  /* 配网成功的 progress 值 */

/* 状态机 */
typedef enum {
    AIC_ST_IDLE = 0,
    AIC_ST_SCANNING = 1,
    AIC_ST_SCAN_DONE = 2,
    AIC_ST_CONNECTING = 3,
    AIC_ST_SUCCESS = 4,
    AIC_ST_FAILED = 5,
} aic_prov_state_t;

/* 错误码 */
typedef enum {
    AIC_ERR_NONE = 0x00,
    AIC_ERR_NO_2G_FOUND = 0x01,
    AIC_ERR_SCAN_TIMEOUT = 0x02,
    AIC_ERR_WRONG_PASSWORD = 0x03,
    AIC_ERR_AP_NOT_FOUND = 0x04,
    AIC_ERR_CONNECT_TIMEOUT = 0x05,
    AIC_ERR_DHCP_FAIL = 0x06,
    AIC_ERR_SSID_TOO_LONG = 0x07,
    AIC_ERR_PASSWORD_INVALID = 0x08,
    AIC_ERR_CHECKSUM_MISMATCH = 0x09,
    AIC_ERR_ALREADY_BOUND = 0x0A,
    AIC_ERR_BIND_FAILED = 0x0B,
} aic_prov_error_t;

/* 能力位 */
#define AIC_CAP_SCAN_2G  0x01
#define AIC_CAP_BLE_PROV 0x02
#define AIC_CAP_BINDING  0x04

typedef struct {
    char ssid[AIC_SSID_MAX + 1];  /* C 字符串，便于上层显示 */
    uint8_t ssid_len;
    int8_t rssi;
    uint8_t auth;    /* bit7=SSID含乱码, bit0-6: 0=open,1=WPA/WPA2,2=WPA3 */
    uint8_t channel;
    uint8_t flags;   /* 主机侧便利字段：bit0=SSID含乱码；线格式里折进 auth bit7 */
} aic_ap_entry_t;

typedef struct {
    uint8_t pkt_id;
    uint8_t ssid_len;
    char ssid[AIC_SSID_MAX + 1];
    uint8_t pwd_len;
    char password[AIC_PWD_MAX + 1];
} aic_wifi_config_t;

/* ---- Device Info · A1C1（19 字节固定）---- */
void aic_proto_encode_devinfo(uint8_t out[19], const char *sn,
                              uint16_t fw_version, uint8_t caps);
bool aic_proto_decode_devinfo(const uint8_t in[19], char sn[AIC_SN_LEN + 1],
                              uint16_t *fw_version, uint8_t *caps);

/* ---- Wi-Fi List · A1C3（Notify 分片）---- */
/* 返回需要发送的分片数；out 缓冲至少 AIC_AP_PER_FRAG 个分片 */
int aic_proto_encode_ap_frags(const aic_ap_entry_t *aps, int ap_count,
                              uint8_t out[][3 + AIC_AP_PER_FRAG * AIC_AP_ENTRY_LEN],
                              uint8_t *out_len);
/* 解析单片，追加到 aps（容量 cap）；返回本片解析出的 AP 数，-1 表示失败 */
int aic_proto_decode_ap_frag(const uint8_t *frag, size_t len,
                             aic_ap_entry_t *aps, int cap);

/* ---- Wi-Fi Config · A1C4（6 片）---- */
void aic_proto_encode_config(const aic_wifi_config_t *cfg,
                             uint8_t out[AIC_CONFIG_FRAGS][1 + 1 + AIC_FRAG_PAYLOAD],
                             uint8_t out_len[AIC_CONFIG_FRAGS]);
/* 重组：从分片里恢复配置。返回 true 表示收齐且校验通过 */
bool aic_proto_decode_config(const uint8_t frags[AIC_CONFIG_FRAGS][1 + 1 + AIC_FRAG_PAYLOAD],
                             const uint8_t frag_lens[AIC_CONFIG_FRAGS],
                             aic_wifi_config_t *cfg);

/* ---- Status · A1C5（3 字节）---- */
void aic_proto_encode_status(uint8_t out[3], aic_prov_state_t state,
                             aic_prov_error_t err, uint8_t progress);
void aic_proto_decode_status(const uint8_t in[3], aic_prov_state_t *state,
                             aic_prov_error_t *err, uint8_t *progress);

/* ---- 工具 ---- */
uint8_t aic_proto_checksum(const uint8_t *data, size_t len);
const char *aic_proto_state_name(aic_prov_state_t s);
const char *aic_proto_error_hint(aic_prov_error_t e);

#ifdef __cplusplus
}
#endif
