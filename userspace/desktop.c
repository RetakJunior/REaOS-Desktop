/* SPDX-License-Identifier: EUPL-1.2 */
/* REaOS live session. Use the kernel's keymap, fbdev and PS/2 mouse ABI. */
#include "desktop/ui.h"
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <errno.h>
#include <time.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#define KDSETMODE 0x4B3A
int mx, my;
bool dirty = true;

long long millis(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec*1000LL + t.tv_nsec/1000000;
}

/* tty strings can straddle reads. Only dispatch standalone Esc after a delay. */
static char escape[24];
static int pending;
static long long deadline;

static void keyboard(unsigned char c)
{
    static const struct { const char *seq; int code; } keys[] = {
        {"[A",UP}, {"[B",DOWN}, {"[C",RIGHT}, {"[D",LEFT}, {"[H",HOME}, {"[F",END},
        {"[3~",DEL}, {"[5~",PGUP}, {"[6~",PGDOWN}, {"[57444u",MENU}, {"OP",MENU}, {"OQ",F2},
        {"[1;3S",QUIT}, {"[24~",F12}, {"\t",SWITCH}
    };
    if (pending) {
        escape[pending-1] = c;
        escape[pending] = 0;
        for (size_t i=0; i<sizeof keys/sizeof *keys; i++)
            if (!strcmp(escape,keys[i].seq)) {
                pending = 0;
                key_event(keys[i].code);
                return;
            }
        if (pending >= 23 || (pending>1 && c>=64 && c<=126)) pending = 0;
        else pending++;
    } else if (c==27) {
        pending = 1;
        deadline = millis()+70;
    } else key_event(c=='\r' ? '\n' : c==127 ? '\b' : c);
}

static void session(int mouse)
{
#ifdef REAOS_X11
    extern bool xsession_start(void);
    extern void xsession_stop(void);
    if (!xsession_start()) return;
#else
    load_preferences();
#endif
    mx = width/2;
    my = height/2;
    render();
    present(true);
    dirty = false;
    printf("REaOS desktop ready %dx%dx%d mouse=%d\n",width,height,depth,mouse>=0);
    fflush(stdout);
    while (running()) {
#ifdef REAOS_X11
        struct pollfd fds[] = {{0,POLLIN,0},{mouse,POLLIN,0}};
        if (poll(fds,2,60)<0 && errno!=EINTR) break;
#else
        struct pollfd fds[] = {{0,POLLIN,0},{mouse,POLLIN,0},{term_fd(),POLLIN,0},{way_fd(),POLLIN,0}};
        if (poll(fds,4,way_fd()>=0 ? 25 : pending ? 70 : 250)<0 && errno!=EINTR) break;
#endif
        int ox=mx, oy=my;
        if (pending && millis()>=deadline) {
            if (pending==1) key_event(27);
            pending=0;
        }
        if (fds[0].revents & (POLLERR|POLLHUP)) break;
        if (fds[0].revents & POLLIN) {
            unsigned char buf[128];
            ssize_t n=read(0,buf,sizeof buf);
            if (n==0) break;
            for (int i=0; i<n; i++) keyboard(buf[i]);
        }
        if (fds[1].revents & POLLIN) {
            uint8_t buf[96];
            ssize_t n=read(mouse,buf,sizeof buf);
            for (int i=0; i+2<n; i+=3) {
                int dx=buf[i+1] - ((buf[i]&16) ? 256 : 0);
                int dy=buf[i+2] - ((buf[i]&32) ? 256 : 0);
                if (!(buf[i]&0xc0)) {
                    mx=clamp(mx+dx,0,width-1);
                    my=clamp(my-dy,0,height-1);
                }
                pointer_event(buf[i]&7);
            }
        }
#ifndef REAOS_X11
        if (fds[2].revents && fds[2].fd==term_fd()) term_read();
        way_process();
#endif
        desktop_tick();
        if (dirty) render();
        if (dirty || mx!=ox || my!=oy) present(dirty);
        dirty=false;
    }
#ifdef REAOS_X11
    xsession_stop();
#else
    way_stop();
    term_stop();
#endif
}

int main(void)
{
    struct termios saved, mode;
    if (tcgetattr(0,&saved)) {
        fprintf(stderr,"desktop: grafik oturumu konsoldan başlatın.\n");
        return 1;
    }
    if (!graphics_open()) {
        fprintf(stderr,"desktop: framebuffer veya masaüstü kaynakları açılamadı.\n");
        return 1;
    }
    int mouse=open("/dev/input/mice",O_RDONLY|O_NONBLOCK|O_CLOEXEC);
    if (ioctl(0,KDSETMODE,1L)) { perror("desktop: KDSETMODE"); return 1; }
    mode=saved;
    cfmakeraw(&mode);
    mode.c_oflag=saved.c_oflag;
    signal(SIGPIPE,SIG_IGN);
    if (!tcsetattr(0,TCSANOW,&mode)) {
        session(mouse);
        tcsetattr(0,TCSANOW,&saved);
    }
    ioctl(0,KDSETMODE,0L);
    if (mouse>=0) close(mouse);
    graphics_close();
    return 0;
}
