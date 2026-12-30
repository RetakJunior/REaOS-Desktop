/* SPDX-License-Identifier: EUPL-1.2 */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#ifdef REAOS_BRAVE_LAB
#define LINUX_TITLE "Brave Linux"
#define LINUX_EXEC "/usr/bin/brave-lab"
#else
#define LINUX_TITLE "Piksel Atölyesi"
#define LINUX_EXEC "/usr/bin/pixels"
#endif

enum { FILES, TERM, NOTES, CALC, PREFS, SYSTEM, LINUX_APP, APPS, ORCHID = APPS };
enum { SMALL, NORMAL, BOLD, LARGE };
enum { BAR = 54, TITLE = 40 };
enum { INK=0x172844, DIM=0x516883, PAPER=0xF4F8FC, WHITE=0xFFFFFF,
       NAVY=0x10213C, HAIR=0xDDE6F0, BLUE=0x1066B9, ICE=0xDCEEFF, MINT=0x60EACF };

enum Action {
    NOTHING, SURFACE, SHORTCUT, START, SEARCH, PIN, LAUNCH, SHOW_ALL, TO_SHELL, CALENDAR,
    MOVE, MINIMIZE, MAXIMIZE, CLOSE, RESIZE,
    LOCATION, ENTRY, SCROLL, CREATE, SAVE, TYPE, DIGIT, BACKDROP, SHOW_ICONS, KEYMAP, PROCESSES,
    STORAGE, BROWSE_HOME, FLUSH_HOME, POWER, CONFIRM_POWER, RENAME_FILE, COPY_FILE, PASTE_FILE
};
enum {
    UP=256, DOWN, LEFT, RIGHT, HOME, END, DEL, PGUP, PGDOWN, MENU, SWITCH, QUIT, F2
};
typedef struct { int x, y, w, h; } Box;
typedef struct { Box box, restore; bool open, hidden, full; } Window;
typedef struct { Box box; enum Action action; int arg, app; } Hit;

extern int width, height, mx, my, depth, background;
extern bool dirty, show_icons;
extern Window windows[APPS];
extern const char *const names[APPS];

static inline int min(int a, int b) { return a < b ? a : b; }
static inline int max(int a, int b) { return a > b ? a : b; }
static inline int clamp(int n, int a, int b) { return max(a, min(n, b)); }
static inline bool inside(Box b, int x, int y) {
    return x >= b.x && y >= b.y && x < b.x+b.w && y < b.y+b.h;
}
static inline bool hover(Box b) { return inside(b, mx, my); }

long long millis(void);
bool graphics_open(void);
void graphics_close(void);
void present(bool all);
void wallpaper(void);
void rect(Box b, unsigned color);
void roundbox(Box b, int radius, unsigned color, int opacity);
void shadow(Box b);
void icon(int id, int x, int y, int side);
int measure(int font, const char *s);
void text(int x, int y, int font, unsigned color, const char *s);
void limited(int x, int y, int font, unsigned color, const char *s, int room);
void center(Box b, int font, unsigned color, const char *s);
int decode(const char **s);
void mono(int x, int y, int cp, unsigned color);

void hit(Box b, enum Action action, int arg);
void button(Box b, const char *s, enum Action action, int arg, bool on);
void launch(int id);
void toast(const char *s);
void render(void);
void key_event(int code);
void pointer_event(int buttons);
void desktop_tick(void);
bool running(void);

void app_open(int id);
void app_draw(int id, Box b);
void app_click(Hit item, bool twice);
void app_key(int id, int code);
bool app_close(int id);
bool save_notes(void);
void term_start(void);
void term_stop(void);
void term_draw(Box b);
void term_key(int code);
int term_fd(void);
void term_read(void);
void term_command(const char *s);

void doc_open(int id);
void doc_draw(int id, Box box);
void doc_click(Hit item, bool twice);
void doc_key(int id, int code);

extern bool persistent;
extern int layout;
bool on_disk(const char *path);
bool sync_home(void);
bool store_file(const char *name, const char *data, size_t len);
bool change_layout(int desired);
void load_preferences(void);
void save_preferences(void);
void draw_storage(Box b);
void open_storage(void);
void browse_home(void);

void way_open(void);
void way_stop(void);
int way_fd(void);
void way_process(void);
void way_draw(Box b);
void way_key(int ch);
void way_pointer(bool over, int buttons);
void blit(Box b, const uint32_t *src, int w, int h);
