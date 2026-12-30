/* SPDX-License-Identifier: EUPL-1.2 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

/* Application callbacks run in a separate, unprivileged Linux process. */
extern uint32_t *pixels;
extern int view_width, view_height;
extern bool redraw;
extern const char app_title[];
int app_start(void);
void app_paint(void);
void app_move(int x,int y);
void app_button(bool down);
void app_key(unsigned code);
void app_exit(void);
