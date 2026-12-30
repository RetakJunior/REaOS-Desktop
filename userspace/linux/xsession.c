/* SPDX-License-Identifier: EUPL-1.2 */
/* Bridge the native REaOS console and framebuffer to a stock X.Org session. */
#define _GNU_SOURCE
#include "../desktop/ui.h"
#include "launch.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#define Window X11Window
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/XWDFile.h>
#include <X11/keysym.h>
#undef Window

extern int XTestFakeKeyEvent(Display *,unsigned int,Bool,unsigned long);
extern int XTestFakeButtonEvent(Display *,unsigned int,Bool,unsigned long);
extern int XTestFakeMotionEvent(Display *,int,int,int,unsigned long);

static Display *display;
static pid_t server,manager;
static bool active;
static const uint32_t *frame;
static char *env[]={"HOME=/home/reaos","USER=reaos","LOGNAME=reaos","SHELL=/usr/bin/bash",
    "XDG_RUNTIME_DIR=/tmp/browser","DISPLAY=:1","LANG=C","PATH=/usr/bin:/bin",
    "XAPPLRESDIR=/etc/X11/app-defaults","PS1=reaos$ ","TERM=xterm",NULL};

static pid_t start(char **args)
{
    pid_t child=fork();
    if (!child) {
        int null=open("/dev/null",O_RDONLY);
        if (null<0 || dup2(null,0)<0 || close_range(3,~0U,0) ||
            linux_identity() || chdir("/home/reaos") ||
            prctl(PR_SET_PDEATHSIG,SIGTERM,0L,0L,0L)) _exit(125);
        signal(SIGPIPE,SIG_DFL);
        execve(args[0],args,env);
        perror(args[0]);
        _exit(127);
    }
    return child;
}

static int mount_apps(void)
{
    char header[2048];
    int ro=0,fd=open("/dev/vda",O_RDONLY|O_CLOEXEC|O_NOFOLLOW);
    if (fd<0) return -1;
    bool ok=!ioctl(fd,0x125e,&ro) && ro && read(fd,header,sizeof header)==sizeof header &&
        !memcmp(header+1024+120,"REAOS_BRAVE",12);
    close(fd);
    if (!ok) { errno=EINVAL; return -1; }
    return mount("/dev/vda","/mnt","ext2",MS_RDONLY|MS_NODEV|MS_NOSUID,NULL);
}

static bool map_frame(void)
{
    const char *path="/tmp/browser/Xvfb_screen0";
    int fd=open(path,O_RDONLY|O_CLOEXEC|O_NOFOLLOW);
    XWDFileHeader head;
    struct stat st;
    if (fd<0) return false;
    if (fstat(fd,&st) || !S_ISREG(st.st_mode) || read(fd,&head,sizeof head)!=sizeof head) {
        close(fd);
        return false;
    }
    uint64_t offset=ntohl(head.header_size)+12ull*ntohl(head.ncolors);
    if (ntohl(head.pixmap_width)!=(unsigned)width || ntohl(head.pixmap_height)!=(unsigned)height ||
        ntohl(head.bits_per_pixel)!=32 || ntohl(head.bytes_per_line)!=(unsigned)width*4 ||
        offset+width*height*4>(uint64_t)st.st_size || offset>65536 || offset%4) {
        fprintf(stderr,"XWD %d x %d stride %d depth %d offset %lu size %ld\n",
          ntohl(head.pixmap_width),ntohl(head.pixmap_height),ntohl(head.bytes_per_line),
          ntohl(head.bits_per_pixel),offset,st.st_size);
        close(fd);
        errno=EINVAL;
        return false;
    }
    void *mem=mmap(NULL,offset+width*height*4,PROT_READ,MAP_SHARED,fd,0);
    close(fd);
    if (mem==MAP_FAILED) return false;
    frame=(uint32_t *)((uint8_t *)mem+offset);
    return true;
}


/* Report the window class on focus changes. No document titles, URLs,
 * keystrokes or command lines are written to the diagnostic console. */
static void report_focus(void)
{
    static Atom focus;
    static X11Window previous;
    static long long next;
    if (millis()<next) return;
    next=millis()+500;
    if (!focus) focus=XInternAtom(display,"_NET_ACTIVE_WINDOW",False);
    Atom type;
    int format;
    unsigned long count,after;
    unsigned char *value=NULL;
    if (XGetWindowProperty(display,DefaultRootWindow(display),focus,0,1,False,
                           XA_WINDOW,&type,&format,&count,&after,&value)!=Success) return;
    X11Window win=count==1 && format==32 ? *(X11Window *)value : None;
    if (value) XFree(value);
    if (win==previous) return;
    previous=win;
    XClassHint hint;
    if (!win || !XGetClassHint(display,win,&hint)) return;
    if (hint.res_class) {
        printf("X11 focus: %.48s\n",hint.res_class);
        fflush(stdout);
        XFree(hint.res_class);
    }
    if (hint.res_name) XFree(hint.res_name);
}

static int xerror(Display *d,XErrorEvent *event)
{
    (void)d;
    /* An app may have closed between the active-window and class queries. */
    if (event->error_code!=BadWindow) fprintf(stderr,"X11 error %d\n",event->error_code);
    return 0;
}

bool xsession_start(void)
{
    struct utsname u;
    if (uname(&u) || strcmp(u.sysname,"REaOS") || access("/etc/reaos-live",F_OK)) return false;
    if (mkdir("/home/reaos",0700) || chown("/home/reaos",1000,1000) ||
        symlink("/usr/share/reaos/Uygulamalar","/home/reaos/Uygulamalar") ||
        symlink("/usr/share/reaos/786143.jpg","/home/reaos/786143.jpg") ||
        mkdir("/tmp/browser",0700) || chown("/tmp/browser",1000,1000) ||
        mkdir("/tmp/browser/cache",0700) || chown("/tmp/browser/cache",1000,1000) || mount_apps()) {
        perror("X11 volume");
        return false;
    }
    char geometry[48];
    snprintf(geometry,sizeof geometry,"%dx%dx24",width,height);
    server=start((char *[]){"/usr/bin/Xvfb",":1","-screen","0",geometry,
        "-nolisten","tcp","-noreset","-fbdir","/tmp/browser",
        "-fp","/usr/share/fonts/X11/misc,/usr/share/fonts/X11/75dpi,built-ins",NULL});
    if (server<=0) return false;
    for (int i=0; i<200 && !display; i++) {
        if (waitpid(server,NULL,WNOHANG)==server) { fputs("Xvfb stopped\n",stderr); return false; }
        usleep(100000);
        display=XOpenDisplay(":1");
    }
    if (!display || !map_frame()) { perror("Xvfb frame"); return false; }
    XSetErrorHandler(xerror);
    manager=start((char *[]){"/usr/bin/jwm","-f","/usr/share/reaos/jwm.xml",NULL});
    if (manager<=0) return false;
    puts("desktop: storage=ram");
    printf("X11 ready: %s %dx%d\n",ServerVendor(display),width,height);
    fflush(stdout);
    active=true;
    return true;
}

void xsession_stop(void)
{
    /* init coordinates shutdown of the server and all clients. */
    XCloseDisplay(display);
    kill(1,SIGUSR2);
}

bool running(void) { return active; }

void render(void) { blit((Box){0,0,width,height},frame,width,height); }

void desktop_tick(void)
{
    if (waitpid(manager,NULL,WNOHANG)==manager) { manager=0; active=false; }
    report_focus();
    dirty=true;
    XFlush(display);
}

void pointer_event(int buttons)
{
    static int prev;
    XTestFakeMotionEvent(display,0,mx,my,0);
    for (int i=0;i<3;i++)
        if ((buttons^prev)&(1<<i)) XTestFakeButtonEvent(display,(int[]){1,3,2}[i],!!(buttons&(1<<i)),0);
    prev=buttons;
}

static void send_key(KeySym key,bool pressed)
{
    KeyCode code=XKeysymToKeycode(display,key);
    if (code) XTestFakeKeyEvent(display,code,pressed,0);
}

void key_event(int code)
{
    if (code==F12) { active=false; return; }
    bool shift=false,ctrl=false,alt=false;
    KeySym key;
    if (code==QUIT) { key=XK_F4; alt=true; }
    else if (code==MENU) key=XK_F1;
    else if (code==F2) key=XK_F2;
    else if (code==SWITCH) { key=XK_Tab; alt=true; }
    else if (code=='\t') key=XK_Tab;
    else if (code=='\n') key=XK_Return;
    else if (code=='\b') key=XK_BackSpace;
    else if (code==27) key=XK_Escape;
    else if (code>=UP && code<=PGDOWN)
        key=(KeySym[]){XK_Up,XK_Down,XK_Left,XK_Right,XK_Home,XK_End,XK_Delete,XK_Page_Up,XK_Page_Down}[code-UP];
    else if (code>0 && code<27) { key='a'+code-1; ctrl=true; }
    else if (code>=32 && code<127) {
        key=code;
        shift=(code>='A' && code<='Z') || strchr("~!@#$%^&*()_+{}|:\"<>?",code);
    } else return;
    if (alt) send_key(XK_Alt_L,true);
    if (ctrl) send_key(XK_Control_L,true);
    if (shift) send_key(XK_Shift_L,true);
    send_key(key,true);
    send_key(key,false);
    if (shift) send_key(XK_Shift_L,false);
    if (ctrl) send_key(XK_Control_L,false);
    if (alt) send_key(XK_Alt_L,false);
}
