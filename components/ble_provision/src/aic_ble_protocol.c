/*
 * aic_ble_protocol.c — AICookie BLE 配网协议编解码实现
 * 纯 C，无 SDK 依赖。
 */
#include "aic_ble_protocol.h"
#include <string.h>

uint8_t aic_proto_checksum(const uint8_t *data, size_t len)
{
    uint8_t x = 0;
    for (size_t i = 0; i < len; ++i) {
        x ^= data[i];
    }
    return x;
}

/* ---------- Device Info ---------- */
void aic_proto_encode_devinfo(uint8_t out[19], const char *sn,
                              uint16_t fw_version, uint8_t caps)
{
    memset(out, 0, 19);
    if (sn) {
        size_t n = strlen(sn);
        if (n > AIC_SN_LEN) n = AIC_SN_LEN;
        memcpy(out, sn, n);
    }
    out[16] = (uint8_t)(fw_version & 0xFF);
    out[17] = (uint8_t)(fw_version >> 8);
    out[18] = caps;
}

bool aic_proto_decode_devinfo(const uint8_t in[19], char sn[AIC_SN_LEN + 1],
                              uint16_t *fw_version, uint8_t *caps)
{
    if (!in) return false;
    if (sn) {
        memcpy(sn, in, AIC_SN_LEN);
        sn[AIC_SN_LEN] = '\0';
    }
    if (fw_version) *fw_version = (uint16_t)in[16] | ((uint16_t)in[17] << 8);
    if (caps) *caps = in[18];
    return true;
}

/* ---------- Wi-Fi List ---------- */
int aic_proto_encode_ap_frags(const aic_ap_entry_t *aps, int ap_count,
                              uint8_t out[][3 + AIC_AP_PER_FRAG * AIC_AP_ENTRY_LEN],
                              uint8_t *out_len)
{
    if (!aps || !out || !out_len || ap_count < 0) return 0;
    int nfrag = (ap_count + AIC_AP_PER_FRAG - 1) / AIC_AP_PER_FRAG;
    if (nfrag == 0) nfrag = 1;  /* 空列表也发一帧，告知扫描完成 */
    for (int f = 0; f < nfrag; ++f) {
        uint8_t *p = out[f];
        p[0] = (uint8_t)f;
        p[1] = (uint8_t)nfrag;
        int base = f * AIC_AP_PER_FRAG;
        int cnt = ap_count - base;
        if (cnt > AIC_AP_PER_FRAG) cnt = AIC_AP_PER_FRAG;
        if (cnt < 0) cnt = 0;
        p[2] = (uint8_t)cnt;
        size_t off = 3;
        for (int i = 0; i < cnt; ++i) {
            const aic_ap_entry_t *a = &aps[base + i];
            memset(p + off, 0, AIC_AP_ENTRY_LEN);
            p[off + 0] = a->ssid_len;
            memcpy(p + off + 1, a->ssid, a->ssid_len);
            p[off + 31] = (uint8_t)a->rssi;
            p[off + 32] = a->auth;
            p[off + 33] = a->channel;
            /* flags 复用 ssid 区最后 1 字节之后的位置：协议里在 AP 条目尾 */
            /* AP_ENTRY_LEN=34: 1 len + 30 ssid + 1 rssi + 1 auth + 1 channel = 34，无 flags 位 */
            /* 为兼容协议定义，flags 编码进 auth 的高位 */
            p[off + 32] |= (uint8_t)((a->flags & 0x01) << 7);
            off += AIC_AP_ENTRY_LEN;
        }
        out_len[f] = (uint8_t)off;
    }
    return nfrag;
}

int aic_proto_decode_ap_frag(const uint8_t *frag, size_t len,
                             aic_ap_entry_t *aps, int cap)
{
    if (!frag || len < 3 || !aps) return -1;
    /* frag[1] == 0xFF 表示扫描失败 */
    if (frag[1] == 0xFF) return -1;
    int cnt = frag[2];
    if (cnt > AIC_AP_PER_FRAG) return -1;
    if (3 + cnt * AIC_AP_ENTRY_LEN > (int)len) return -1;
    int parsed = 0;
    for (int i = 0; i < cnt; ++i) {
        if (parsed >= cap) break;
        const uint8_t *p = frag + 3 + i * AIC_AP_ENTRY_LEN;
        aic_ap_entry_t *a = &aps[parsed];
        memset(a, 0, sizeof(*a));
        a->ssid_len = p[0];
        if (a->ssid_len > AIC_SSID_MAX) a->ssid_len = AIC_SSID_MAX;
        memcpy(a->ssid, p + 1, a->ssid_len);
        a->ssid[a->ssid_len] = '\0';
        a->rssi = (int8_t)p[31];
        a->flags = (uint8_t)((p[32] >> 7) & 0x01);
        a->auth = (uint8_t)(p[32] & 0x7F);
        a->channel = p[33];
        ++parsed;
    }
    return parsed;
}

/* ---------- Wi-Fi Config ---------- */
void aic_proto_encode_config(const aic_wifi_config_t *cfg,
                             uint8_t out[AIC_CONFIG_FRAGS][1 + 1 + AIC_FRAG_PAYLOAD],
                             uint8_t out_len[AIC_CONFIG_FRAGS])
{
    uint8_t raw[AIC_CONFIG_LEN];
    memset(raw, 0, sizeof(raw));
    raw[0] = cfg->pkt_id;
    raw[1] = cfg->ssid_len;
    memcpy(raw + 2, cfg->ssid, cfg->ssid_len);
    raw[32] = cfg->pwd_len;
    memcpy(raw + 33, cfg->password, cfg->pwd_len);
    raw[97] = aic_proto_checksum(raw, 97);

    int off = 0;
    for (int i = 0; i < AIC_CONFIG_FRAGS; ++i) {
        int remain = AIC_CONFIG_LEN - off;
        int n = remain > AIC_FRAG_PAYLOAD ? AIC_FRAG_PAYLOAD : remain;
        out[i][0] = (uint8_t)i;
        out[i][1] = (uint8_t)AIC_CONFIG_FRAGS;
        memcpy(out[i] + 2, raw + off, n);
        out_len[i] = (uint8_t)(n + 2);
        off += n;
    }
}

bool aic_proto_decode_config(const uint8_t frags[AIC_CONFIG_FRAGS][1 + 1 + AIC_FRAG_PAYLOAD],
                             const uint8_t frag_lens[AIC_CONFIG_FRAGS],
                             aic_wifi_config_t *cfg)
{
    uint8_t raw[AIC_CONFIG_LEN];
    memset(raw, 0, sizeof(raw));
    int off = 0;
    for (int i = 0; i < AIC_CONFIG_FRAGS; ++i) {
        /* frags 是定长二维数组，指针恒非空；只校验长度字段 */
        if (frag_lens[i] < 2 || frag_lens[i] > 1 + 1 + AIC_FRAG_PAYLOAD) return false;
        if (frags[i][0] != i || frags[i][1] != AIC_CONFIG_FRAGS) return false;
        int n = frag_lens[i] - 2;
        if (n < 0 || n > AIC_FRAG_PAYLOAD) return false;
        if (off + n > AIC_CONFIG_LEN) return false;
        memcpy(raw + off, frags[i] + 2, n);
        off += n;
    }
    if (off != AIC_CONFIG_LEN) return false;
    if (raw[97] != aic_proto_checksum(raw, 97)) return false;
    if (raw[1] > AIC_SSID_MAX) return false;
    if (raw[32] != 0 && !(raw[32] >= 8 && raw[32] <= AIC_PWD_MAX)) return false;

    memset(cfg, 0, sizeof(*cfg));
    cfg->pkt_id = raw[0];
    cfg->ssid_len = raw[1];
    memcpy(cfg->ssid, raw + 2, cfg->ssid_len);
    cfg->ssid[cfg->ssid_len] = '\0';
    cfg->pwd_len = raw[32];
    memcpy(cfg->password, raw + 33, cfg->pwd_len);
    cfg->password[cfg->pwd_len] = '\0';
    return true;
}

/* ---------- Status ---------- */
void aic_proto_encode_status(uint8_t out[3], aic_prov_state_t state,
                             aic_prov_error_t err, uint8_t progress)
{
    out[0] = (uint8_t)state;
    out[1] = (uint8_t)err;
    out[2] = progress;
}

void aic_proto_decode_status(const uint8_t in[3], aic_prov_state_t *state,
                             aic_prov_error_t *err, uint8_t *progress)
{
    if (state) *state = (aic_prov_state_t)in[0];
    if (err) *err = (aic_prov_error_t)in[1];
    if (progress) *progress = in[2];
}

/* ---------- 工具 ---------- */
const char *aic_proto_state_name(aic_prov_state_t s)
{
    switch (s) {
        case AIC_ST_IDLE:       return "IDLE";
        case AIC_ST_SCANNING:   return "SCANNING";
        case AIC_ST_SCAN_DONE:  return "SCAN_DONE";
        case AIC_ST_CONNECTING: return "CONNECTING";
        case AIC_ST_SUCCESS:    return "SUCCESS";
        case AIC_ST_FAILED:     return "FAILED";
        default:                return "UNKNOWN";
    }
}

const char *aic_proto_error_hint(aic_prov_error_t e)
{
    switch (e) {
        case AIC_ERR_NONE:             return "";
        case AIC_ERR_NO_2G_FOUND:      return "附近没有 2.4G 网络，请重搜";
        case AIC_ERR_SCAN_TIMEOUT:     return "扫描超时，请重搜";
        case AIC_ERR_WRONG_PASSWORD:   return "密码错误，请重输";
        case AIC_ERR_AP_NOT_FOUND:     return "该网络已消失，请重搜";
        case AIC_ERR_CONNECT_TIMEOUT:  return "连接超时，请重试";
        case AIC_ERR_DHCP_FAIL:        return "未获取到地址，请重试";
        case AIC_ERR_SSID_TOO_LONG:    return "网络名过长，请重选";
        case AIC_ERR_PASSWORD_INVALID: return "密码位数不对，请重输";
        case AIC_ERR_CHECKSUM_MISMATCH:return "数据校验失败，请重发";
        case AIC_ERR_ALREADY_BOUND:    return "设备已绑定其他账号";
        case AIC_ERR_BIND_FAILED:      return "绑定失败，请重试";
        default:                       return "未知错误";
    }
}
