/* SPDX-License-Identifier: EUPL-1.2 */
/* Standalone Linux ELF. Uses standard Wayland client APIs, no REaOS syscalls. */
#define _GNU_SOURCE
#include "window.h"
#include <linux/input-event-codes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/utsname.h>
#include <unistd.h>
#include <wayland-client.h>
#include "xdg-client.h"

static struct wl_compositor *compositor;
static struct wl_shm *shm;
static struct wl_surface *surface;
static struct xdg_wm_base *shell;
static struct wl_buffer *buffer;
bool redraw;
static bool busy,waiting,ready,running=true;
uint32_t *pixels;
int view_width,view_height;
static int next_w=656,next_h=445;
#define UNUSED __attribute__((unused))
#define POINTER void *d UNUSED, struct wl_pointer *p UNUSED
static void enter(POINTER,uint32_t seq UNUSED,struct wl_surface *s UNUSED,wl_fixed_t x,wl_fixed_t y)
{
    app_move(wl_fixed_to_int(x),wl_fixed_to_int(y));
}

static void motion(POINTER,uint32_t t UNUSED,wl_fixed_t x,wl_fixed_t y)
{
    app_move(wl_fixed_to_int(x),wl_fixed_to_int(y));
}

static void leave(POINTER,uint32_t seq UNUSED,struct wl_surface *s UNUSED) { app_button(false); }

static void button(POINTER,uint32_t seq UNUSED,uint32_t t UNUSED,uint32_t key,uint32_t state)
{
    if (key!=BTN_LEFT) return;
    app_button(state);
}

#define KEYBOARD void *d UNUSED,struct wl_keyboard *k UNUSED
static void keymap(KEYBOARD,uint32_t fmt UNUSED,int fd,uint32_t size UNUSED) { close(fd); }
static void focus(KEYBOARD,uint32_t seq UNUSED,struct wl_surface *s UNUSED,struct wl_array *held UNUSED) {}
static void blur(KEYBOARD,uint32_t seq UNUSED,struct wl_surface *s UNUSED) {}
static void key(KEYBOARD,uint32_t seq UNUSED,uint32_t t UNUSED,uint32_t code,uint32_t state)
{
    if (state) app_key(code);
}

static void caps(void *d UNUSED,struct wl_seat *seat,uint32_t mask)
{
    static const struct wl_pointer_listener listener={.enter=enter,.leave=leave,.motion=motion,.button=button};
    static const struct wl_keyboard_listener keyboard={.keymap=keymap,.enter=focus,.leave=blur,.key=key};
    if (mask&WL_SEAT_CAPABILITY_KEYBOARD) wl_keyboard_add_listener(wl_seat_get_keyboard(seat),&keyboard,NULL);
    if (mask&WL_SEAT_CAPABILITY_POINTER) wl_pointer_add_listener(wl_seat_get_pointer(seat),&listener,NULL);
}

static void ping(void *d UNUSED,struct xdg_wm_base *base,uint32_t serial) { xdg_wm_base_pong(base,serial); }

static void global(void *d UNUSED,struct wl_registry *registry,uint32_t id,const char *name,uint32_t version UNUSED)
{
    static const struct wl_seat_listener seat={.capabilities=caps};
    static const struct xdg_wm_base_listener wm={.ping=ping};
    if (!strcmp(name,"wl_compositor")) compositor=wl_registry_bind(registry,id,&wl_compositor_interface,1);
    if (!strcmp(name,"wl_shm")) shm=wl_registry_bind(registry,id,&wl_shm_interface,1);
    if (!strcmp(name,"wl_seat")) wl_seat_add_listener(wl_registry_bind(registry,id,&wl_seat_interface,1),&seat,NULL);
    if (!strcmp(name,"xdg_wm_base")) {
        shell=wl_registry_bind(registry,id,&xdg_wm_base_interface,1);
        xdg_wm_base_add_listener(shell,&wm,NULL);
    }
}

static void configured(void *d UNUSED,struct xdg_surface *xdg,uint32_t serial)
{
    xdg_surface_ack_configure(xdg,serial);
    ready=redraw=true;
}

static void resize(void *d UNUSED,struct xdg_toplevel *win UNUSED,int x,int y,struct wl_array *states UNUSED)
{
    if (x>=540 && x<=1920) next_w=x;
    if (y>=250 && y<=1080) next_h=y;
}

static void quit(void *d UNUSED,struct xdg_toplevel *win UNUSED) { running=false; }
static void released(void *d UNUSED,struct wl_buffer *buf UNUSED) { busy=false; }

static void frame_done(void *d UNUSED,struct wl_callback *cb,uint32_t t UNUSED)
{
    wl_callback_destroy(cb);
    waiting=false;
}

static int allocate(void)
{
    static const struct wl_buffer_listener listener={.release=released};
    if (buffer) { wl_buffer_destroy(buffer); munmap(pixels,view_width*view_height*4); }
    view_width=next_w; view_height=next_h;
    int fd=memfd_create("wayland-frame",MFD_CLOEXEC);
    if (fd<0 || ftruncate(fd,view_width*view_height*4)) return -1;
    pixels=mmap(NULL,view_width*view_height*4,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);
    if (pixels==MAP_FAILED) return -1;
    struct wl_shm_pool *pool=wl_shm_create_pool(shm,fd,view_width*view_height*4);
    close(fd);
    buffer=wl_shm_pool_create_buffer(pool,0,view_width,view_height,view_width*4,WL_SHM_FORMAT_XRGB8888);
    wl_shm_pool_destroy(pool);
    return wl_buffer_add_listener(buffer,&listener,NULL);
}

int main(void)
{
    if (app_start()) return 1;
    if (atexit(app_exit)) return 1;
    struct wl_display *display=wl_display_connect(NULL);
    if (!display) { perror("wayland client: connect"); return 1; }
    static const struct wl_registry_listener globals={.global=global};
    static const struct xdg_surface_listener configure={.configure=configured};
    static const struct xdg_toplevel_listener top={.configure=resize,.close=quit};
    wl_registry_add_listener(wl_display_get_registry(display),&globals,NULL);
    if (wl_display_roundtrip(display)<0 || !compositor || !shm || !shell) return 2;
    surface=wl_compositor_create_surface(compositor);
    struct xdg_surface *xdg=xdg_wm_base_get_xdg_surface(shell,surface);
    xdg_surface_add_listener(xdg,&configure,NULL);
    struct xdg_toplevel *win=xdg_surface_get_toplevel(xdg);
    xdg_toplevel_add_listener(win,&top,NULL);
    xdg_toplevel_set_title(win,app_title);
    wl_surface_commit(surface);
    static const struct wl_callback_listener frame={.done=frame_done};
    while (running && wl_display_dispatch(display)>=0) {
        if (!running || !ready || !redraw || busy || waiting) continue;
        if ((!buffer || view_width!=next_w || view_height!=next_h) && allocate()) { perror("wayland client: buffer"); return 3; }
        app_paint();
        wl_callback_add_listener(wl_surface_frame(surface),&frame,NULL);
        waiting=true;
        wl_surface_attach(surface,buffer,0,0);
        wl_surface_damage(surface,0,0,view_width,view_height);
        wl_surface_commit(surface);
        busy=true;
        redraw=false;
    }
    wl_display_disconnect(display);
    return 0;
}
