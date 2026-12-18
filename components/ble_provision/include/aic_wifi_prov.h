/*
 * aic_wifi_prov.h — Wi-Fi 配网执行层（ESP32-S3）
 *
 * 职责：真正去扫 Wi-Fi、真正去连网，并把结果通过 BLE 回推给手机。
 * 与 BLE 传输层解耦：本模块只调用 aic_ble_gatt_notify_*，不碰 GATT 细节。
 *
 * 契约：ble-provisioning/PROTOCOL.md v1.0
 *   - 只上报 2.4G、非隐藏的 AP
 *   - 状态机 IDLE → SCANNING → SCAN_DONE → CONNECTING → SUCCESS/FAILED
 */
#pragma once

#include "aic_ble_protocol.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 初始化 STA 模式 Wi-Fi、事件处理器、连接超时定时器。必须在 BLE 之前或之后均可调用一次。 */
void aic_wifi_prov_init(void);

/* 手机请求扫描（由 BLE 的 A1C2 写触发）。非阻塞，结果走 Notify。 */
void aic_wifi_prov_request_scan(void);

/* 手机下发配网数据（A1C4 收齐后触发）。校验 → 保存 → 连接 → 回推状态。 */
void aic_wifi_prov_apply(const aic_wifi_config_t *cfg);

/* 开机尝试读取 NVS 中保存的 Wi-Fi 凭据并自动后台回连，返回是否找到历史凭据。 */
bool aic_wifi_prov_autoconnect(void);

/* 清除 NVS 中保存的 Wi-Fi 凭据并断开连接。 */
void aic_wifi_prov_clear(void);

bool aic_wifi_prov_connected(void);
bool aic_wifi_prov_has_creds(void);
const char *aic_wifi_prov_ssid(void);
const char *aic_wifi_prov_ip(void);

#ifdef __cplusplus
}
#endif
