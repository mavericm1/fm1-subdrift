/* SPDX-License-Identifier: MPL-2.0 */
#pragma once
#include "plat.h"

#define APP_NAME "SUBDRIFT"
#define APP_SPLASH
void app_splash(void);
#define APP_BLOCK 128u
#define APP_TOUCH
#define APP_SYSEX  /* enables USB session detection for releasing disconnected keyboards */
int app_sysex(const uint8_t *p, uint32_t n);
#define APP_CANVAS_PX (240u * 144u)
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u}

#define APP_FILES
int app_file(uint32_t i, plat_file_info_t *f);
int app_file_read(uint32_t i, uint32_t off, uint8_t *dst, uint32_t n);
int app_file_begin(uint32_t i, uint32_t size);
int app_file_write(uint32_t i, uint32_t off, const uint8_t *src, uint32_t n);
int app_file_commit(uint32_t i, uint32_t size, uint32_t crc);
int app_file_delete(uint32_t i);
int app_file_busy(void);

void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);
#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
