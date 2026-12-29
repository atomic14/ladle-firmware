/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Chris Greening
 *
 * WPKT: headers of the Wi-Fi packets the ESP32-C5 decodes on the tuned channel.
 * Receive only.  The Wi-Fi driver already runs in promiscuous mode; this keeps
 * the start of each packet: addresses, and for beacons and probe responses the
 * network name.  Packet contents are never stored or sent.
 *
 *   WPKT ON [<mask>]  collect: 1 management, 2 control, 4 data (default 7)
 *   WPKT?             "WPKT <packets> <bytes> <crc32> <lost>" + records, oldest first
 *   WPKT OFF
 *
 * Record, little endian: u8 size, u8 type (0 management, 1 control, 2 data,
 * 3 other), i8 rssi, i8 noise, u8 rate, u8 format, u8 channel, u8 state,
 * u16 length on air, u16 0, u32 receive time (Wi-Fi clock, us), u32 time of
 * delivery (TIME?, low 32 bits), then the header bytes. */
#pragma once
#define WP_BUF 4096u
typedef struct __attribute__((packed)) {
    uint8_t size, type; int8_t rssi, noise; uint8_t rate, format, channel, state;
    uint16_t length, zero; uint32_t t_mac, t_us;
} wp_rec_t;
static uint8_t *wp_mem;                     /* two halves: one fills while the other is sent */
static volatile unsigned wp_half, wp_used, wp_count, wp_lost;
static portMUX_TYPE wp_lock = portMUX_INITIALIZER_UNLOCKED;

/* Bytes worth keeping: no more than the MAC header, plus the name element of beacons. */
static unsigned wp_header(const uint8_t *p, unsigned len, wifi_promiscuous_pkt_type_t type) {
    unsigned want;
    if (type == WIFI_PKT_MGMT) {
        want = 24;
        if (len >= 38 && (p[0] == 0x80 || p[0] == 0x50) && p[36] == 0 && p[37] <= 32) want = 38 + p[37];
    } else if (type == WIFI_PKT_CTRL) want = 16;
    else if (type == WIFI_PKT_DATA && len >= 2) want = 24 + ((p[1] & 3) == 3 ? 6 : 0) + (p[0] & 0x80 ? 2 : 0);   /* 4th address, QoS */
    else want = 0;
    return want < len ? want : len;
}
static void wp_receive(void *buf, wifi_promiscuous_pkt_type_t type) {   /* Wi-Fi task */
    const wifi_promiscuous_pkt_t *p = buf;
    unsigned len = p->rx_ctrl.sig_len, body = len > 4 ? len - 4 : 0, n = wp_header(p->payload, body, type);
    wp_rec_t r = {.size = (uint8_t)(sizeof(r) + n), .type = (uint8_t)type, .rssi = p->rx_ctrl.rssi, .noise = p->rx_ctrl.noise_floor,
                  .rate = p->rx_ctrl.rate, .format = p->rx_ctrl.cur_bb_format, .channel = p->rx_ctrl.channel, .state = p->rx_ctrl.rx_state,
                  .length = (uint16_t)len, .t_mac = p->rx_ctrl.timestamp, .t_us = (uint32_t)esp_timer_get_time()};
    portENTER_CRITICAL(&wp_lock);
    if (!wp_mem || wp_used + r.size > WP_BUF) wp_lost++;
    else {
        uint8_t *o = wp_mem + wp_half * WP_BUF + wp_used;
        memcpy(o, &r, sizeof(r)); memcpy(o + sizeof(r), p->payload, n);
        wp_used += r.size; wp_count++;
    }
    portEXIT_CRITICAL(&wp_lock);
}
static bool wifi_packets_command(const char *line) {
    unsigned mask = 7; char extra;
    if (!strcmp(line, "WPKT?")) {
        if (!wp_mem) { reply("ERR wpkt_off\n"); return true; }
        portENTER_CRITICAL(&wp_lock);
        const uint8_t *d = wp_mem + wp_half * WP_BUF; unsigned bytes = wp_used, count = wp_count, lost = wp_lost;
        wp_half ^= 1; wp_used = wp_count = wp_lost = 0;
        portEXIT_CRITICAL(&wp_lock);
        char h[64]; snprintf(h, sizeof(h), "WPKT %u %u %08" PRIx32 " %u\n", count, bytes, esp_rom_crc32_le(0, d, bytes), lost);
        if (send_bytes(h, strlen(h)) && bytes) (void)send_bytes(d, bytes);
        return true;
    }
    if (!strcmp(line, "WPKT OFF")) {
        (void)esp_wifi_set_promiscuous_rx_cb(NULL);
        portENTER_CRITICAL(&wp_lock); uint8_t *m = wp_mem; wp_mem = NULL; portEXIT_CRITICAL(&wp_lock);
        free(m); reply("OK\n"); return true;
    }
    if (!strcmp(line, "WPKT ON") || (sscanf(line, "WPKT ON %u %c", &mask, &extra) == 1 && mask && mask <= 7)) {
        if (!wp_mem) {
            uint8_t *m = heap_caps_malloc(2 * WP_BUF, MALLOC_CAP_8BIT);
            if (!m) { reply("ERR wpkt_memory\n"); return true; }
            wp_half = wp_used = wp_count = wp_lost = 0; wp_mem = m;
        }
        wifi_promiscuous_filter_t f = {.filter_mask = mask}, c = {.filter_mask = WIFI_PROMIS_CTRL_FILTER_MASK_ALL};
        bool ok = esp_wifi_set_promiscuous_filter(&f) == ESP_OK && esp_wifi_set_promiscuous_ctrl_filter(&c) == ESP_OK &&
                  esp_wifi_set_promiscuous_rx_cb(wp_receive) == ESP_OK;
        reply(ok ? "OK\n" : "ERR wpkt_wifi\n"); return true;
    }
    return false;
}
