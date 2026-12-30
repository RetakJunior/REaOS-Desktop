/* SPDX-License-Identifier: EUPL-1.2 */
/* One private Wayland connection per application. No public display socket.
 * The desktop owns the window frame, Linux clients only supply wl_shm content. */
#define _GNU_SOURCE
#include "ui.h"
#include "../linux/launch.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <sys/mman.h>
#include <linux/input-event-codes.h>
#include <sys/wait.h>
#include <wayland-server.h>
#include "xdg-server.h"

typedef struct wl_resource Resource;
typedef struct wl_client Client;
static struct {
    struct wl_display *display;
    Resource *surface, *xdg, *top, *pointer, *keyboard, *pending;
    struct wl_listener buffer_gone;
    struct wl_list callbacks;
    pid_t pid;
    Box box;
    uint32_t *frame, initial_serial;
    int w,h,buttons;
    bool entered,configured,acked,attached;
} way;

static void release(Client *c, Resource *r)
{
    (void)c;
    wl_resource_destroy(r);
}

static void forget(Resource *r)
{
    Resource **slot=wl_resource_get_user_data(r);
    if (slot && *slot==r) *slot=NULL;
}

static Resource *create(Client *c, const struct wl_interface *type, uint32_t id,
                        const void *impl, Resource **slot)
{
    if (slot && *slot) {
        wl_client_post_implementation_error(c,"Only one %s is supported",type->name);
        return NULL;
    }
    Resource *r=wl_resource_create(c,type,1,id);
    if (!r) { wl_client_post_no_memory(c); return NULL; }
    if (slot) *slot=r;
    wl_resource_set_implementation(r,impl,slot,forget);
    return r;
}

static void detach(void)
{
    if (way.pending) wl_list_remove(&way.buffer_gone.link);
    way.pending=NULL;
}

static void destroyed(struct wl_listener *listener, void *data)
{
    (void)listener; (void)data;
    detach();
}

static void attach(Client *c, Resource *r, Resource *buffer, int32_t x, int32_t y)
{
    (void)c; (void)r; (void)x; (void)y;
    detach();
    way.attached=true;
    if (buffer) {
        way.pending=buffer;
        way.buffer_gone.notify=destroyed;
        wl_resource_add_destroy_listener(buffer,&way.buffer_gone);
    }
}

static void unlink_callback(Resource *r)
{
    wl_list_remove(wl_resource_get_link(r));
}

static void callback(Client *c, Resource *r, uint32_t id)
{
    (void)r;
    Resource *cb=wl_resource_create(c,&wl_callback_interface,1,id);
    if (!cb) { wl_client_post_no_memory(c); return; }
    wl_resource_set_implementation(cb,NULL,NULL,unlink_callback);
    wl_list_insert(&way.callbacks,wl_resource_get_link(cb));
}

static void configure(void)
{
    if (!way.top || !way.xdg) return;
    struct wl_array states;
    wl_array_init(&states);
    xdg_toplevel_send_configure(way.top,min(way.box.w,1920),min(way.box.h,1080),&states);
    uint32_t serial=wl_display_next_serial(way.display);
    if (!way.configured) way.initial_serial=serial;
    xdg_surface_send_configure(way.xdg,serial);
    way.configured=true;
}

static void commit(Client *c, Resource *r)
{
    if (!way.configured && !way.pending) configure();
    if (way.pending) {
        struct wl_shm_buffer *buf=wl_shm_buffer_get(way.pending);
        if (!way.acked || !buf) {
            wl_client_post_implementation_error(c,"Expected configured wl_shm surface");
            return;
        }
        int w=wl_shm_buffer_get_width(buf), h=wl_shm_buffer_get_height(buf);
        int stride=wl_shm_buffer_get_stride(buf);
        uint32_t format=wl_shm_buffer_get_format(buf);
        if (w<1 || w>1920 || h<1 || h>1080 || stride<w*4 || stride>16384 ||
            (format!=WL_SHM_FORMAT_XRGB8888 && format!=WL_SHM_FORMAT_ARGB8888)) {
            wl_resource_post_error(r,WL_SURFACE_ERROR_INVALID_SIZE,"Unsupported frame");
            return;
        }
        bool first=!way.frame;
        uint32_t *copy=realloc(way.frame,(size_t)w*h*4);
        if (!copy) { wl_client_post_no_memory(c); return; }
        wl_shm_buffer_begin_access(buf);
        const uint8_t *src=wl_shm_buffer_get_data(buf);
        for (int y=0; y<h; y++) memcpy(copy+y*w,src+y*stride,w*4);
        wl_shm_buffer_end_access(buf);
        if (first || w!=way.w || h!=way.h) {
            printf("wayland: frame %dx%d\n",w,h);
            fflush(stdout);
        }
        way.frame=copy;
        way.w=w;
        way.h=h;
        wl_buffer_send_release(way.pending);
        detach();
        dirty=true;
    } else if (way.attached) {
        free(way.frame);
        way.frame=NULL;
        dirty=true;
    }
    way.attached=false;
    Resource *cb,*next;
    wl_resource_for_each_safe(cb,next,&way.callbacks) {
        wl_callback_send_done(cb,millis());
        wl_resource_destroy(cb);
    }
}

/* Full repaint and opaque composition in this first software backend. */
static void area(Client *c, Resource *r, int32_t x, int32_t y, int32_t w, int32_t h)
{
    (void)c; (void)r; (void)x; (void)y; (void)w; (void)h;
}

static void region(Client *c, Resource *r, Resource *shape)
{
    (void)c; (void)r; (void)shape;
}

static void new_surface(Client *c, Resource *r, uint32_t id)
{
    (void)r;
    static const struct wl_surface_interface impl={
        .destroy=release,.attach=attach,.damage=area,.frame=callback,
        .set_opaque_region=region,.set_input_region=region,.commit=commit
    };
    create(c,&wl_surface_interface,id,&impl,&way.surface);
}

static void new_region(Client *c, Resource *r, uint32_t id)
{
    (void)r;
    static const struct wl_region_interface impl={.destroy=release,.add=area,.subtract=area};
    create(c,&wl_region_interface,id,&impl,NULL);
}

static void title(Client *c, Resource *r, const char *s)
{
    (void)c; (void)r; (void)s;
}

static void toplevel(Client *c, Resource *r, uint32_t id)
{
    (void)r;
    static const struct xdg_toplevel_interface impl={
        .destroy=release,.set_title=title,.set_app_id=title
    };
    create(c,&xdg_toplevel_interface,id,&impl,&way.top);
}

static void ack(Client *c, Resource *r, uint32_t serial)
{
    (void)c;
    if (!way.configured || serial<way.initial_serial || serial>wl_display_get_serial(way.display)) {
        wl_resource_post_error(r,XDG_SURFACE_ERROR_INVALID_SERIAL,"Unexpected configure serial");
        return;
    }
    way.acked=true;
}

static void shell_surface(Client *c, Resource *r, uint32_t id, Resource *surface)
{
    (void)r;
    if (surface!=way.surface) { wl_client_post_implementation_error(c,"Unknown surface"); return; }
    static const struct xdg_surface_interface impl={
        .destroy=release,.get_toplevel=toplevel,.set_window_geometry=area,.ack_configure=ack
    };
    create(c,&xdg_surface_interface,id,&impl,&way.xdg);
}

static void cursor(Client *c, Resource *r, uint32_t s, Resource *surface, int32_t x, int32_t y)
{
    (void)c; (void)r; (void)s; (void)surface; (void)x; (void)y;
}

static void get_pointer(Client *c, Resource *r, uint32_t id)
{
    (void)r;
    static const struct wl_pointer_interface impl={.set_cursor=cursor};
    create(c,&wl_pointer_interface,id,&impl,&way.pointer);
}

/* The console gives translated characters, not raw scancodes. Advertise
 * NO_KEYMAP and forward only shortcuts with an unambiguous evdev mapping. */
static void get_keyboard(Client *c, Resource *r, uint32_t id)
{
    (void)r;
    Resource *keyboard=create(c,&wl_keyboard_interface,id,NULL,&way.keyboard);
    if (!keyboard) return;
    int fd=memfd_create("empty-keymap",MFD_CLOEXEC);
    if (fd<0) { wl_client_post_no_memory(c); return; }
    wl_keyboard_send_keymap(keyboard,WL_KEYBOARD_KEYMAP_FORMAT_NO_KEYMAP,fd,0);
    close(fd);
}

void way_key(int ch)
{
    Resource *k=way.keyboard;
    if (!k || !way.surface || !way.frame) return;
    int code;
    if (ch>='1' && ch<='9') code=KEY_1+ch-'1';
    else if (ch=='0') code=KEY_0;
    else if (ch=='g') code=KEY_G;
    else if (ch=='z') code=KEY_Z;
    else if (ch=='c') code=KEY_C;
    else return;
    struct wl_array held;
    wl_array_init(&held);
    wl_keyboard_send_enter(k,wl_display_next_serial(way.display),way.surface,&held);
    wl_keyboard_send_key(k,wl_display_next_serial(way.display),millis(),code,WL_KEYBOARD_KEY_STATE_PRESSED);
    wl_keyboard_send_key(k,wl_display_next_serial(way.display),millis(),code,WL_KEYBOARD_KEY_STATE_RELEASED);
    wl_keyboard_send_leave(k,wl_display_next_serial(way.display),way.surface);
}

static void bind_global(Client *c, void *data, uint32_t version, uint32_t id)
{
    (void)version;
    static const struct wl_compositor_interface comp={.create_surface=new_surface,.create_region=new_region};
    static const struct xdg_wm_base_interface shell={.destroy=release,.get_xdg_surface=shell_surface};
    static const struct wl_seat_interface seat={.get_pointer=get_pointer,.get_keyboard=get_keyboard};
    if (data==&wl_compositor_interface) create(c,data,id,&comp,NULL);
    else if (data==&xdg_wm_base_interface) create(c,data,id,&shell,NULL);
    else {
        Resource *r=create(c,data,id,&seat,NULL);
        if (r) wl_seat_send_capabilities(r,WL_SEAT_CAPABILITY_POINTER|WL_SEAT_CAPABILITY_KEYBOARD);
    }
}

void way_pointer(bool over, int buttons)
{
    Resource *p=way.pointer;
    if (!p || !way.surface || !way.frame) return;
    Box b=way.box;
    if (!over || !hover(b)) {
        if (!way.entered) return;
        if (way.buttons) wl_pointer_send_button(p,wl_display_next_serial(way.display),
            millis(),BTN_LEFT,WL_POINTER_BUTTON_STATE_RELEASED);
        wl_pointer_send_leave(p,wl_display_next_serial(way.display),way.surface);
        way.entered=false;
        way.buttons=0;
        return;
    }
    wl_fixed_t x=wl_fixed_from_int((mx-b.x)*way.w/b.w);
    wl_fixed_t y=wl_fixed_from_int((my-b.y)*way.h/b.h);
    if (!way.entered) wl_pointer_send_enter(p,wl_display_next_serial(way.display),way.surface,x,y);
    way.entered=true;
    wl_pointer_send_motion(p,millis(),x,y);
    if ((buttons&1)!=way.buttons) {
        way.buttons=buttons&1;
        wl_pointer_send_button(p,wl_display_next_serial(way.display),millis(),BTN_LEFT,way.buttons);
    }
}

void way_stop(void)
{
    if (way.pid>0) {
        if (way.top) {
            xdg_toplevel_send_close(way.top);
            wl_display_flush_clients(way.display);
        }
        int attempts=10;
#ifdef REAOS_BRAVE_LAB
        if (way.top) attempts=1400;  /* Browser.close drains outstanding processes. */
#endif
        while (attempts-- && !waitpid(way.pid,NULL,WNOHANG)) usleep(5000);
        if (!waitpid(way.pid,NULL,WNOHANG)) {
            kill(way.pid,SIGKILL);
            while (waitpid(way.pid,NULL,0)<0 && errno==EINTR) {}
        }
    }
    if (way.display) {
        detach();
        wl_display_destroy_clients(way.display);
        wl_display_destroy(way.display);
    }
    free(way.frame);
    memset(&way,0,sizeof way);
}

#ifdef REAOS_BRAVE_LAB
#include <sys/utsname.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/stat.h>

/* This code is only compiled into the offline browser test ISO. Never
 * use a user profile or accept a writable disk for the test runtime. */
static int prepare_lab(void)
{
    struct utsname info;
    if (uname(&info) || strcmp(info.sysname,"REaOS") || access("/etc/reaos-live",F_OK)) {
        errno=EPERM;
        return -1;
    }
    if (!access("/mnt/brave/brave",X_OK)) return 0;
    char header[2048];
    int ro=0, fd=open("/dev/vda",O_RDONLY|O_CLOEXEC|O_NOFOLLOW);
    if (fd<0) return -1;
    bool match=!ioctl(fd,0x125e,&ro) && ro &&
        read(fd,header,sizeof header)==sizeof header &&
        !memcmp(header+1024+120,"REAOS_BRAVE",12);
    close(fd);
    if (!match) { errno=EINVAL; return -1; }
    if (mkdir("/tmp/browser",0700) || chown("/tmp/browser",1000,1000) ||
        mount("/dev/vda","/mnt","ext2",MS_RDONLY|MS_NODEV|MS_NOSUID,NULL)) return -1;
    puts("brave: read-only test mounted");
    fflush(stdout);
    return 0;
}
#endif

void way_open(void)
{
    int pair[2];
#ifdef REAOS_BRAVE_LAB
    if (prepare_lab()) goto failed;
#endif
    way.display=wl_display_create();
    wl_list_init(&way.callbacks);
    const struct wl_interface *types[]={&wl_compositor_interface,&xdg_wm_base_interface,&wl_seat_interface};
    if (!way.display || wl_display_init_shm(way.display)) goto failed;
    for (size_t i=0; i<sizeof types/sizeof *types; i++)
        if (!wl_global_create(way.display,types[i],1,(void *)types[i],bind_global)) goto failed;
    if (socketpair(AF_UNIX,SOCK_STREAM|SOCK_CLOEXEC,0,pair)) goto failed;
    if (!wl_client_create(way.display,pair[0])) { close(pair[0]); close(pair[1]); goto failed; }
    way.pid=fork();
    if (way.pid==0) {
        char *env[]={"WAYLAND_SOCKET=3","LANG=C","PATH=/usr/bin:/bin",NULL};
        char *args[]={LINUX_EXEC,NULL};
        int null=open("/dev/null",O_RDWR);
        if (null<0 || dup2(null,0)<0 || dup2(pair[1],3)<0 || fcntl(3,F_SETFD,0) ||
            close_range(4,~0U,0) || linux_identity() || chdir("/tmp")) {
            perror("wayland: child");
            _exit(126);
        }
        signal(SIGPIPE,SIG_DFL);
        execve(args[0],args,env);
        perror("wayland: exec");
        _exit(127);
    }
    close(pair[1]);
    if (way.pid>0) return;
failed:
    perror("wayland");
    way_stop();
}

int way_fd(void)
{
    return way.display ? wl_event_loop_get_fd(wl_display_get_event_loop(way.display)) : -1;
}

void way_process(void)
{
    if (!way.display) return;
    int status;
    if (waitpid(way.pid,&status,WNOHANG)==way.pid) {
        printf("wayland: client ended status=%d\n",status);
        fflush(stdout);
        way.pid=0;
        way_stop();
        dirty=true;
        return;
    }
    if (wl_event_loop_dispatch(wl_display_get_event_loop(way.display),0)<0 && errno!=EINTR)
        way_stop();
    if (way.display) wl_display_flush_clients(way.display);
}

void way_draw(Box b)
{
    bool changed=b.w!=way.box.w || b.h!=way.box.h;
    way.box=b;
    if (changed && way.configured) configure();
    if (way.frame) blit(b,way.frame,way.w,way.h);
    else if (!way.display) center(b,NORMAL,DIM,"Uygulama durdu. Pencereyi kapatıp yeniden açın.");
    else {
        rect(b,NAVY);
        icon(LINUX_APP,b.x+b.w/2-24,b.y+b.h/2-65,48);
        center(b,BOLD,WHITE,LINUX_TITLE " açılıyor...");
#ifdef REAOS_BRAVE_LAB
        b.y+=32;
        center(b,SMALL,MINT,"Çevrimdışı test sayfası hazırlanıyor. İlk açılış zaman alabilir.");
#endif
    }
}
