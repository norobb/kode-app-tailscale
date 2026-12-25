/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file app_main.c
 * @brief Tailscale on the Kode Dot: join the tailnet, show the own address and the peers.
 */
#include <stdio.h>
#include <string.h>

#include "kode.h"
#include "microlink.h"
#include "qrcode.h"

#define SHOWN_PEERS 7       /* shortcut: no paging; add it when 7 lines are not enough */
#define QR_SIDE     264U    /* fits under a title (KODE_CANVAS_BODY_H_TITLE) */

KODE_APP_MANIFEST("Tailscale", "tools");

static void show(const char *line)
{
    kode_screen_new("Tailscale");
    kode_screen_add_text(line);
}

static void draw_qr(esp_qrcode_handle_t qr)
{
    int const n = esp_qrcode_get_size(qr);
    int const px = (int)QR_SIDE / (n + 4);             /* 2 modules of quiet zone per side */
    int const off = ((int)QR_SIDE - (n * px)) / 2;
    kode_canvas_t const c = kode_screen_add_canvas(QR_SIDE, QR_SIDE);

    kode_canvas_fill(c, kode_rgb(255, 255, 255));
    for (int y = 0; y < n; y++) {
        for (int x = 0; x < n; x++) {
            if (esp_qrcode_get_module(qr, x, y)) {
                kode_fill_rect(c, off + (x * px), off + (y * px), px, px, kode_rgb(0, 0, 0));
            }
        }
    }
}

static void show_login(microlink_t *ml)
{
    char url[MICROLINK_AUTH_URL_MAX];
    esp_qrcode_config_t cfg = ESP_QRCODE_CONFIG_DEFAULT();

    if (ESP_OK != microlink_get_auth_url(ml, url, sizeof(url))) {
        show("Warte auf Login-Link ...");
        return;
    }
    cfg.display_func = draw_qr;
    kode_screen_new("Anmelden");
    if (ESP_OK != esp_qrcode_generate(&cfg, url)) {
        kode_screen_add_text("QR-Code fehlgeschlagen");
    }
}

/* One line per widget; redraws only on change, so the screen does not flicker. */
static void show_connected(microlink_t *ml, bool force)
{
    static char last[SHOWN_PEERS + 1][96];
    char now[SHOWN_PEERS + 1][96] = {0};
    char ip[16];
    int const total = microlink_get_peer_count(ml);

    microlink_ip_to_str(microlink_get_vpn_ip(ml), ip);
    snprintf(now[0], sizeof(now[0]), "%s  (%d Peers)", ip, total);
    for (int i = 0, row = 1; (i < total) && (row <= SHOWN_PEERS); i++) {
        microlink_peer_info_t p;
        if (ESP_OK != microlink_get_peer_info(ml, i, &p)) {
            continue;
        }
        microlink_ip_to_str(p.vpn_ip, ip);
        p.hostname[strcspn(p.hostname, ".")] = '\0';    /* short name, not the FQDN */
        snprintf(now[row++], sizeof(now[0]), "%.20s %s%s", p.hostname, ip,
                 p.direct_path ? " direkt" : (p.online ? " online" : ""));
    }
    if (!force && (0 == memcmp(now, last, sizeof(now)))) {
        return;
    }
    memcpy(last, now, sizeof(now));
    show(now[0]);
    for (int row = 1; (row <= SHOWN_PEERS) && ('\0' != now[row][0]); row++) {
        kode_screen_add_text(now[row]);
    }
}

void app_main(void)
{
    kode_init();

    show("Verbinde WLAN ...");
    while (!kode_wifi_connect(NULL, NULL)) {            /* a network kodeOS remembers */
        show("Kein WLAN. Zuerst im kodeOS verbinden.");
        kode_delay(5000);
    }

    microlink_config_t const cfg = {
        .device_name = "kode-dot",
        .enable_derp = true,
        .enable_stun = true,
        .enable_disco = true,
        .max_peers = CONFIG_ML_MAX_PEERS,
    };
    microlink_t * const ml = microlink_init(&cfg);
    if ((NULL == ml) || (ESP_OK != microlink_start(ml))) {
        show("Tailscale startet nicht (siehe Konsole).");
        return;
    }

    microlink_state_t shown = ML_STATE_IDLE;
    bool have_url = false;
    for (;;) {
        microlink_state_t const s = microlink_get_state(ml);
        bool const changed = (s != shown);

        shown = s;
        if (ML_STATE_CONNECTED == s) {
            show_connected(ml, changed);
        } else if (ML_STATE_NEEDS_LOGIN == s) {
            char url[MICROLINK_AUTH_URL_MAX];
            bool const got = (ESP_OK == microlink_get_auth_url(ml, url, sizeof(url)));
            if (changed || (got != have_url)) {
                have_url = got;
                show_login(ml);
            }
        } else if (changed) {
            show((ML_STATE_AUTH_FAILED == s) ? "Anmeldung abgelehnt." :
                 (ML_STATE_RECONNECTING == s) ? "Verbinde neu ..." : "Verbinde mit Tailscale ...");
        }
        kode_delay(1000);
    }
}
