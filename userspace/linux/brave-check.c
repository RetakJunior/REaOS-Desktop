/* SPDX-License-Identifier: EUPL-1.2 */
/* Installed only in the disposable Brave diagnostic image. */
#define _GNU_SOURCE
#include "window.h"
#include <png.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <sys/prctl.h>
#include <unistd.h>

const char app_title[]="Brave Linux";
enum { WIDTH=656, HEIGHT=445 };
static uint32_t frame[WIDTH*HEIGHT];
static int px,py;
static pid_t browser;

/* Messages on the private Chromium testing pipe are NUL-terminated JSON.
 * Skip asynchronous events and match a single outstanding request by id. */
static char reply[1024*1024];
static char session[65];
static FILE *to_browser, *from_browser;

static int request(const char *method,const char *params)
{
    static unsigned id;
    ++id;
    char tag[32];
    snprintf(tag,sizeof tag,"{\"id\":%u,",id);
    printf("brave: %s\n",method);
    fflush(stdout);
    fprintf(to_browser,"%s\"method\":\"%s\",\"params\":%s",tag,method,params);
    if (*session) fprintf(to_browser,",\"sessionId\":\"%s\"",session);
    fputc('}',to_browser);
    fputc(0,to_browser);
    if (fflush(to_browser)) return 1;
    for (;;) {
        size_t i=0;
        int ch;
        while ((ch=fgetc(from_browser))>0 && i<sizeof reply-1) reply[i++]=ch;
        if (ch!=0) return 1;
        reply[i]=0;
        if (!strncmp(reply,tag,strlen(tag))) break;
    }
    if (strcmp(method,"Page.captureScreenshot")) printf("brave: %.180s\n",reply);
    fflush(stdout);
    return strstr(reply,"\"error\":")!=NULL;
}

static int connect_page(int out,int in)
{
    to_browser=fdopen(out,"w");
    from_browser=fdopen(in,"r");
    if (!to_browser || !from_browser) return 1;
    if (request("Browser.getVersion","{}")) return 1;
    if (request("Target.createTarget","{\"url\":\"file:///usr/share/reaos/brave.html\"}")) return 1;
    char target[65],params[160];
    const char *p=strstr(reply,"\"targetId\":\"");
    if (!p || sscanf(p,"\"targetId\":\"%64[0-9A-Fa-f]\"",target)!=1) return 1;
    snprintf(params,sizeof params,"{\"targetId\":\"%s\",\"flatten\":true}",target);
    if (request("Target.attachToTarget",params)) return 1;
    p=strstr(reply,"\"sessionId\":\"");
    if (!p || sscanf(p,"\"sessionId\":\"%64[0-9A-Fa-f]\"",session)!=1) return 1;
    if (request("Emulation.setDeviceMetricsOverride",
                "{\"width\":656,\"height\":445,\"deviceScaleFactor\":1,\"mobile\":false}")) return 1;
    for (int i=0; i<60; i++) {
        if (request("Runtime.evaluate","{\"expression\":\"document.readyState==='complete' && !!document.querySelector('output')\"}"))
            return 1;
        if (strstr(reply,"\"value\":true")) return 0;
        usleep(200000);
    }
    return 1;
}

/* Decode the base64 CDP payload in place, only for a bounded PNG frame. */
static int snapshot(void)
{
    if (request("Page.captureScreenshot","{\"format\":\"png\"}")) return 1;
    char *p=strstr(reply,"\"data\":\"");
    if (!p) return 1;
    p+=8;
    static const char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    unsigned bits=0, count=0;
    size_t size=0;
    for (char *src=p; *src && *src!='"' && *src!='='; src++) {
        const char *value=strchr(alphabet,*src);
        if (!value) return 1;
        bits=(bits<<6)|(unsigned)(value-alphabet);
        count+=6;
        if (count>=8) {
            count-=8;
            p[size++]=(char)(bits>>count);
        }
    }
    png_image image={.version=PNG_IMAGE_VERSION};
    if (!png_image_begin_read_from_memory(&image,p,size)) return 1;
    image.format=PNG_FORMAT_BGRA;
    bool ok=image.width==WIDTH && image.height==HEIGHT &&
        png_image_finish_read(&image,NULL,frame,0,NULL);
    png_image_free(&image);
    if (!ok) return 1;
    printf("brave: PNG %dx%d %zu bytes\n",WIDTH,HEIGHT,size);
    fflush(stdout);
    redraw=true;
    return 0;
}

void app_paint(void)
{
    for (int y=0; y<view_height; y++)
        for (int x=0; x<view_width; x++)
            pixels[y*view_width+x]=frame[(y*HEIGHT/view_height)*WIDTH+x*WIDTH/view_width];
}

void app_move(int x,int y) { px=x; py=y; }
void app_key(unsigned code) { (void)code; }

void app_button(bool down)
{
    if (!down || !view_width || !view_height) return;
    char params[160];
    for (int i=0;i<2;i++) {
        snprintf(params,sizeof params,"{\"type\":\"%s\",\"x\":%d,\"y\":%d,\"button\":\"left\",\"clickCount\":1}",
            i?"mouseReleased":"mousePressed",px*WIDTH/view_width,py*HEIGHT/view_height);
        if (request("Input.dispatchMouseEvent",params)) exit(1);
    }
    if (request("Runtime.evaluate","{\"expression\":\"document.querySelector('output').textContent\"}") ||
        snapshot()) exit(1);
}

void app_exit(void)
{
    if (browser<=0) return;
    *session=0;
    if (to_browser && from_browser) request("Browser.close","{}");

    int status;
    if (waitpid(browser,&status,0)==browser) {
        printf("brave: page exit=%d signal=%d\n",WIFEXITED(status)?WEXITSTATUS(status):-1,
               WIFSIGNALED(status)?WTERMSIG(status):0);
        fflush(stdout);
    }
    if (to_browser) fclose(to_browser);
    if (from_browser) fclose(from_browser);
}

static void execute(bool page)
{
    char *env[]={"HOME=/tmp/browser","XDG_RUNTIME_DIR=/tmp/browser","LANG=C",
                 "LD_LIBRARY_PATH=/mnt/lib","PATH=/usr/bin:/bin",NULL};
    char *version[]={"/mnt/brave/brave","--version",NULL};
    char *args[]={"/mnt/brave/brave","--headless","--no-first-run","--disable-gpu",
                  "--disable-background-networking","--user-data-dir=/tmp/browser/profile",
                  "--remote-debugging-pipe","--disable-extensions","--disable-component-update",
                  "--disable-sync","--no-default-browser-check","about:blank",NULL};
    if (prctl(PR_SET_PDEATHSIG,SIGTERM,0L,0L,0L) ||
        getppid()==1 || close_range(page?5:3,~0U,0)) _exit(125);
    execve(version[0],page ? args : version,env);
    perror("brave: execve");
    _exit(127);
}

int app_start(void)
{
    if (getuid()!=1000 || geteuid()!=1000 || access("/etc/reaos-live",F_OK)) return 1;
    pid_t version=fork();
    if (!version) execute(false);
    int status;
    if (version<0 || waitpid(version,&status,0)!=version || status) return 1;
    printf("brave: version exit=0 uid=%d\n",getuid());
    fflush(stdout);
    int input[2],output[2];
    if (pipe(input) || pipe(output)) return 1;
    browser=fork();
    if (browser<0) return 1;
    if (!browser) {
        if (dup2(input[0],3)<0 || dup2(output[1],4)<0) _exit(125);
        execute(true);
    }
    close(input[0]);
    close(output[1]);
    signal(SIGPIPE,SIG_IGN);
    if (connect_page(input[1],output[0]) || snapshot()) {
        fputs("brave: could not render local page\n",stderr);
        app_exit();
        return 1;
    }
    return 0;
}
