/* SPDX-License-Identifier: MIT
 * Copyright 2026 Kolbjørn Lyslo */
/* Conducting FM-1 (the new app: fm1-base, the audio engine, the conductor). The app's half of the contract with the platform
 * (device/unity.c, host/plat_host.c). */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "CONDUCTING FM-1"
#define CN_VERSION "0.5.2"                /* shown at power-on and on GLOBAL; raised with each build handed out */
#define APP_SPLASH_RGB RGB(150, 190, 220)
#define APP_PALETTE 2                    /* CYAN (gfx.c PALETTES) */
#define APP_BLOCK 256u                   /* frames per audio block: 5.8 ms at 44.1 kHz */
#define APP_TOUCH                        /* velocity and pressure from the keys (lib/touch.h) */
#define FRS_LEAD 0                       /* (the engine's LEAD voice: not built) */
#define APP_OVERLOAD                     /* the render took over 90 % of its time: the engine sheds (app.c) */
void app_overload(void);
#define FM1B_UAC_DEEP 1                  /* the USB audio input a half deeper: the engine's renders take most of their
                                          * time */

/* the store (store.c): the player's settings, the panel calibration (the platform's: where every firmware for the FM-1
 * keeps it), what plays now, the 16 scenes, the sound presets of DRONE, ARP, BASS and DRUMS; and their flash
 * offsets, a pair of sectors each, down from the calibration's */
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_WORK, OBJ_SC0, OBJ_PR0 = OBJ_SC0 + 16, OBJ_NOBJ = OBJ_PR0 + 4 };
#define APP_STORE_MAP {0xFC000u, 0xDC000u, 0xDA000u,                                                               \
                       0xD8000u, 0xD6000u, 0xD4000u, 0xD2000u, 0xD0000u, 0xCE000u, 0xCC000u, 0xCA000u,              \
                       0xC8000u, 0xC6000u, 0xC4000u, 0xC2000u, 0xC0000u, 0xBE000u, 0xBC000u, 0xBA000u,              \
                       0xB8000u, 0xB6000u, 0xB4000u, 0xB2000u}

/* backup and restore over USB (fm1.toml backup; base/tools/fm1_backup.py): everything but the calibration */
#define APP_BACKUP_OBJS {OBJ_SETTINGS, OBJ_WORK,                                                                    \
                         OBJ_SC0, OBJ_SC0 + 1, OBJ_SC0 + 2, OBJ_SC0 + 3, OBJ_SC0 + 4, OBJ_SC0 + 5, OBJ_SC0 + 6,     \
                         OBJ_SC0 + 7, OBJ_SC0 + 8, OBJ_SC0 + 9, OBJ_SC0 + 10, OBJ_SC0 + 11, OBJ_SC0 + 12,          \
                         OBJ_SC0 + 13, OBJ_SC0 + 14, OBJ_SC0 + 15, OBJ_PR0, OBJ_PR0 + 1, OBJ_PR0 + 2, OBJ_PR0 + 3}
#define APP_BACKUP_MAGIC 0x4B424E43u     /* "CNBK" */
#define APP_BACKUP_VERSION 1u
#define APP_BACKUP_WHAT "replaces all scenes"
#define APP_BACKUP_BUF cn_io             /* (store.c's record buffer) */
int app_backup_playing(void);
void app_backup_flush(void);
void app_backup_hold(int on);
void app_backup_restored(void);

#define APP_SPLASH                       /* the logo at power-on (ui.c) */
void app_splash(void);
#define APP_REDRAW                       /* the whole screen again (the mirror lost a part) */
void app_redraw(void);

/* the contract: the platform calls these */
void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);

#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
