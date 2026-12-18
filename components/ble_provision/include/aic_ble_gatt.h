/*
 * aic_ble_gatt.h — ESP32-S3 NimBLE GATT server for AICookie 配网
 */
#pragma once

#include "aic_ble_protocol.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 配网事件回调，运行在 NimBLE host 任务上下文，不要做阻塞操作 */
typedef struct {
    void (*on_scan_request)(void *ctx);                    /* 手机请求开始扫描 */
    void (*on_config)(const aic_wifi_config_t *cfg, void *ctx); /* 收到配网数据 */
    void (*on_bind)(const uint8_t *token, size_t len, void *ctx);
    void *ctx;
} aic_ble_events_t;

/* 初始化 BLE 配网服务（含 NimBLE host、GATT、广播），非阻塞。
 *
 * 返回 ESP_OK 表示 host 已启动（广播要等 sync 完成后才拉起）；
 * 返回值不代表「广播已开始」。失败只会让配网不可用，**绝不 abort 整机**，
 * 所以调用方可以忽略返回值，也可以据此打个日志。 */
esp_err_t aic_ble_gatt_init(const aic_ble_events_t *events);

/* 覆盖设备 SN。不设置则由 Wi-Fi STA MAC 派生（AC + 12 位十六进制）。
 * 屏幕二维码、广播名、A1C1 读到的 SN 必须同源，所以只在这里改。
 * 必须在 aic_ble_gatt_init() 之前调用。 */
void aic_ble_gatt_set_sn(const char *sn);

/* 当前生效的 SN（未设置时是 MAC 派生的默认值）。初始化后可用于屏幕二维码。 */
const char *aic_ble_gatt_sn(void);

/* 设备侧推送 Wi-Fi 扫描结果（按协议分片发 Notify） */
void aic_ble_gatt_notify_ap_list(const aic_ap_entry_t *aps, int count);

/* 设备侧推送配网状态 */
void aic_ble_gatt_notify_status(aic_prov_state_t state,
                                aic_prov_error_t err, uint8_t progress);

/* 设备侧推送绑定回执 */
void aic_ble_gatt_notify_bind_result(uint8_t result, aic_prov_error_t err);

/* 是否有已连接的手机客户端 */
bool aic_ble_gatt_client_connected(void);

#ifdef __cplusplus
}
#endif
