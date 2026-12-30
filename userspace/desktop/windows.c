/* SPDX-License-Identifier: EUPL-1.2 */
/* Window stacking, taskbar, launcher and input routing. */
#include "ui.h"
#include <strings.h>
#include <time.h>
#include <sys/utsname.h>
#include <signal.h>
#include <unistd.h>

const char *const names[APPS] = {
    "Dosyalar", "Terminal", "Not Defteri", "Hesap Makinesi", "Ayarlar", "Sistem", LINUX_TITLE
};
Window windows[APPS];
bool show_icons=true;
static int stack[APPS], count, selected=-1;
static int layer=-1, nhits;
static Hit hits[1024];
static bool active=true;
static enum { NONE, LAUNCHER, CONTEXT, DATE, SHUTDOWN } popup;
static int menu_x, menu_y, pick;
static char search[32], message[128];
static long long hide_message;
static int drag=-1, dx, dy;
static bool resizing;
static int hovered=-1;
static struct tm now;

bool running(void) { return active; }

static void trace(const char *event, int id)
{
    printf("desktop: %s %s\n",event,id<0 ? "" : names[id]);
    fflush(stdout);
}

void toast(const char *s)
{
    snprintf(message,sizeof message,"%s",s);
    hide_message=millis()+2400;
    dirty=true;
}

static int front(void)
{
    for (int i=count-1; i>=0; --i)
        if (!windows[stack[i]].hidden) return stack[i];
    return -1;
}

static void remove_layer(int id)
{
    for (int i=0; i<count; i++)
        if (stack[i]==id) {
            count--;
            memmove(stack+i,stack+i+1,(count-i)*sizeof *stack);
            return;
        }
}

static void focus(int id)
{
    remove_layer(id);
    stack[count++]=id;
    windows[id].hidden=false;
    selected=-1;
    dirty=true;
}

static Box initial(int id)
{
    int w=min(width-32, (int[]){640,720,540,320,478,484,660}[id]);
    int h=min(height-BAR-24, (int[]){415,370,366,414,330,338,488}[id]);
    int offset=(id%3-1)*min(width/10,105);
    int x=clamp((width-w)/2+offset,16,width-w-16);
    int y=clamp((height-BAR-h)/2+(id%3-1)*28,12,height-BAR-h-12);
    return (Box){x,y,w,h};
}

void launch(int id)
{
    popup=NONE;
    Window *w=&windows[id];
    if (!w->open) {
        *w=(Window){.box=initial(id),.open=true};
        app_open(id);
    }
    focus(id);
    trace("open",id);
}

static void maximize(int id)
{
    Window *w=&windows[id];
    if (w->full) w->box=w->restore;
    else {
        w->restore=w->box;
        w->box=(Box){0,0,width,height-BAR};
    }
    w->full=!w->full;
    trace(w->full ? "maximize" : "restore",id);
    dirty=true;
}

static void close_window(int id)
{
    if (!app_close(id)) return;
    windows[id].open=false;
    remove_layer(id);
    dirty=true;
    trace("close",id);
}

static void leave(void)
{
    if (save_notes()) active=false;
}

/* Rebuild hit regions in paint order. A window's surface blocks all controls
 * behind it, even in parts of a window with no actionable widget. */
void hit(Box b, enum Action action, int arg)
{
    if (nhits<(int)(sizeof hits/sizeof *hits))
        hits[nhits++]=(Hit){b,action,arg,layer};
}

static int target(void)
{
    for (int i=nhits-1; i>=0; i--)
        if (hover(hits[i].box)) return i;
    return -1;
}

void button(Box b, const char *s, enum Action action, int arg, bool on)
{
    bool hot=hover(b) && (layer<0 || (front()==layer && !popup));
    roundbox(b,7,on ? BLUE : hot ? ICE : 0xE9EFF6,255);
    center(b,NORMAL,on ? WHITE : INK,s);
    hit(b,action,arg);
}

static void window(int id)
{
    layer=id;
    Box b=windows[id].box;
    bool top=front()==id;
    int r=windows[id].full ? 0 : 11;
    if (r) shadow(b);
    roundbox(b,r,top ? 0xA1C5EA : 0x99A8BC,255);
    hit(b,SURFACE,0);
    roundbox((Box){b.x+1,b.y+1,b.w-2,b.h-2},r,WHITE,255);
    hit((Box){b.x,b.y,b.w,TITLE},MOVE,id);
    icon(id,b.x+13,b.y+8,24);
    text(b.x+46,b.y+11,BOLD,top ? INK : DIM,names[id]);
    for (int i=0; i<3; i++) {
        Box k={b.x+b.w-118+i*38,b.y+4,34,31};
        hit(k,MINIMIZE+i,id);
        unsigned c=INK;
        if (hover(k) && top && !popup) {
            roundbox(k,6,i==2 ? 0xCA3F57 : ICE,255);
            if (i==2) c=WHITE;
        }
        int x=k.x+11, y=k.y+10;
        if (!i) rect((Box){x,y+8,12,2},c);
        if (i==1) {
            if (windows[id].full) rect((Box){x+3,y-2,10,10},c);
            rect((Box){x,y,11,11},c);
            rect((Box){x+1,y+2,9,8},WHITE);
        }
        if (i==2) for (int j=0; j<11; j++) {
            rect((Box){x+j,y+j,2,1},c);
            rect((Box){x+10-j,y+j,2,1},c);
        }
    }
    rect((Box){b.x+1,b.y+TITLE-1,b.w-2,1},HAIR);
    Box content={b.x+2,b.y+TITLE,b.w-4,b.h-TITLE-3};
    app_draw(id,content);
    if (!windows[id].full) {
        hit((Box){b.x+b.w-18,b.y+b.h-18,18,18},RESIZE,id);
        for (int i=0; i<3; i++)
            rect((Box){b.x+b.w-7-i*3,b.y+b.h-7,2,2},0x96ACC2);
    }
    layer=-1;
}

static void shortcuts(void)
{
    if (!show_icons) return;
    int step=min(96,(height-BAR-12)/APPS);
    for (int i=0; i<APPS; i++) {
        Box b={9,9+step*i,120,step-2};
        hit(b,SHORTCUT,i);
        if (selected==i || (hover(b) && !popup))
            roundbox(b,9,0xAFDAFF,selected==i ? 95 : 48);
        int size=step>=80 ? 48 : 32;
        int label=b.y+b.h-23;
        int pad=measure(SMALL,names[i])+14;
        int x=b.x+(b.w-pad)/2;
        icon(i,b.x+(b.w-size)/2,label-size-5,size);
        Box chip={x,label,pad,21};
        roundbox(chip,7,0x031936,153);
        center(chip,SMALL,WHITE,names[i]);
    }
}

static void taskbar(void)
{
    int y=height-BAR;
    roundbox((Box){0,y,width,BAR},0,0x081831,232);
    rect((Box){0,y,width,1},0x628AB2);
    Box start={9,y+6,115,42};
    hit(start,START,0);
    if (hover(start)||popup==LAUNCHER) roundbox(start,9,0x284566,255);
    icon(ORCHID,17,y+11,32);
    text(54,y+17,BOLD,WHITE,"REaOS");
    rect((Box){132,y+13,1,28},0x42536E);
    for (int i=0; i<APPS; i++) {
        Box b={144+i*51,y+5,46,44};
        hit(b,PIN,i);
        if (front()==i || hover(b))
            roundbox(b,8,front()==i ? 0x2C4E70 : 0x213955,255);
        icon(i,b.x+7,y+10,32);
        if (windows[i].open) {
            int len=front()==i ? 24 : 9;
            roundbox((Box){b.x+(46-len)/2,y+46,len,3},1,front()==i ? MINT : 0xABBFD4,255);
        }
    }
    if (width>=780) {
        Box disk={width-272,y+9,136,36};
        roundbox(disk,10,hover(disk) ? 0x335980 : 0x213854,255);
        roundbox((Box){disk.x+14,y+23,9,9},4,persistent ? MINT : 0xFFD479,255);
        text(disk.x+30,y+19,SMALL,WHITE,persistent ? "Kalıcı disk" : "Geçici oturum");
        hit(disk,STORAGE,1);
    }
    char s[32];
    Box clock={width-124,y+4,104,46};
    hit(clock,CALENDAR,0);
    if (hover(clock)||popup==DATE) roundbox(clock,8,0x213955,255);
    strftime(s,sizeof s,"%H:%M",&now);
    center((Box){clock.x,y+7,clock.w,20},BOLD,WHITE,s);
    strftime(s,sizeof s,"%d.%m.%Y",&now);
    center((Box){clock.x,y+28,clock.w,17},SMALL,0xDCEEFF,s);
    rect((Box){width-14,y+9,1,36},0x6783A2);
    hit((Box){width-17,y,17,BAR},SHOW_ALL,0);
}

static bool match(int i)
{
    return !strncasecmp(names[i],search,strlen(search));
}

static void launcher(void)
{
    Box b={10,height-BAR-394,314,384};
    shadow(b);
    roundbox(b,14,NAVY,251);
    icon(ORCHID,b.x+18,b.y+12,32);
    text(b.x+62,b.y+15,LARGE,WHITE,"REaOS");
    text(b.x+213,b.y+22,SMALL,MINT,"Uygulamalar");
    Box input={b.x+14,b.y+54,b.w-28,33};
    roundbox(input,7,0x233B59,255);
    hit(input,SEARCH,0);
    text(input.x+12,input.y+8,NORMAL,search[0]?WHITE:0xBAD1E8,
         search[0]?search:"Uygulama ara...");
    int row=0;
    for (int i=0; i<APPS; i++) {
        if (!match(i)) continue;
        Box a={b.x+12,b.y+96+row++*34,b.w-24,33};
        if (hover(a)||pick==i) roundbox(a,7,0x294C70,255);
        icon(i,a.x+10,a.y+7,24);
        text(a.x+48,a.y+10,NORMAL,WHITE,names[i]);
        if (windows[i].open) roundbox((Box){a.x+a.w-21,a.y+16,6,6},3,MINT,255);
        hit(a,LAUNCH,i);
    }
    if (!row) text(b.x+24,b.y+116,NORMAL,WHITE,"Sonuç bulunamadı");
    rect((Box){b.x+16,b.y+336,b.w-32,1},0x3A5373);
    Box exit={b.x+12,b.y+342,172,34};
    if (hover(exit)) roundbox(exit,7,0x294C70,255);
    text(exit.x+12,exit.y+8,NORMAL,WHITE,"Konsola dön");
    text(exit.x+128,exit.y+9,SMALL,MINT,"F12");
    hit(exit,TO_SHELL,0);
    Box power={b.x+199,b.y+342,103,34};
    roundbox(power,8,hover(power)?0xA93854:0x374561,255);
    center(power,NORMAL,WHITE,"Kapat");
    hit(power,POWER,0);
}

static void calendar(void)
{
    Box b={width-302,height-BAR-306,290,296};
    static const char *months[]={"Ocak","Şubat","Mart","Nisan","Mayıs","Haziran",
        "Temmuz","Ağustos","Eylül","Ekim","Kasım","Aralık"};
    static const char *days[]={"Pt","Sa","Ça","Pe","Cu","Ct","Pz"};
    int year=now.tm_year+1900, month=now.tm_mon;
    int count_days=(int[]){31,28,31,30,31,30,31,31,30,31,30,31}[month];
    if (month==1 && !(year%4) && (year%100 || !(year%400))) count_days++;
    shadow(b);
    roundbox(b,13,NAVY,255);
    char label[48];
    snprintf(label,sizeof label,"%s %d",months[month],year);
    text(b.x+21,b.y+16,LARGE,WHITE,label);
    for (int i=0;i<7;i++)
        center((Box){b.x+12+i*38,b.y+54,38,24},SMALL,MINT,days[i]);
    int start=(now.tm_wday-now.tm_mday+35)%7;
    for (int d=1; d<=count_days; d++) {
        int k=start+d-1;
        Box slot={b.x+15+(k%7)*38,b.y+80+(k/7)*34,32,31};
        if (d==now.tm_mday) roundbox(slot,10,BLUE,255);
        snprintf(label,sizeof label,"%d",d);
        center(slot,NORMAL,WHITE,label);
    }
}

static void power_dialog(void)
{
    Box b={(width-426)/2,(height-BAR-188)/2,426,188};
    roundbox((Box){0,0,width,height},0,0x06142C,85);
    hit((Box){0,0,width,height},NOTHING,0);
    shadow(b);
    roundbox(b,13,WHITE,255);
    icon(ORCHID,b.x+22,b.y+20,32);
    text(b.x+70,b.y+22,LARGE,INK,"REaOS kapatılsın mı?");
    text(b.x+24,b.y+70,NORMAL,INK,persistent ? "Notlar kaydedilecek ve Ev diski eşitlenecek." :
         "Bu geçici oturumdaki dosyalar silinecek.");
    text(b.x+24,b.y+94,SMALL,DIM,"Açık uygulamalar ve terminal oturumu kapanacak.");
    button((Box){b.x+142,b.y+132,122,36},"Vazgeç",NOTHING,0,false);
    button((Box){b.x+277,b.y+132,124,36},"Kapat",CONFIRM_POWER,0,true);
}

static void power_off(void)
{
    if (!save_notes()) return;
    if (!sync_home()) { toast("Disk eşitlenemedi. Kapatma iptal edildi."); return; }
    /* Only the live guest init handles this request. */
    struct utsname u;
    if (uname(&u) || strcmp(u.sysname,"REaOS") || access("/etc/reaos-live",F_OK) ||
        kill(1,SIGUSR2)) toast("REaOS kapatma isteği reddedildi");
}

void render(void)
{
    time_t t=time(NULL);
    gmtime_r(&t,&now);
    nhits=0;
    wallpaper();
    shortcuts();
    for (int i=0;i<count;i++) if (!windows[stack[i]].hidden) window(stack[i]);
    taskbar();
    if (popup) hit((Box){0,0,width,height-BAR},NOTHING,0);
    if (popup==LAUNCHER) launcher();
    if (popup==DATE) calendar();
    if (popup==SHUTDOWN) power_dialog();
    if (popup==CONTEXT) {
        Box b={menu_x,menu_y,198,132};
        shadow(b);
        roundbox(b,10,WHITE,255);
        button((Box){b.x+8,b.y+8,182,35},"Not Defteri",LAUNCH,NOTES,false);
        button((Box){b.x+8,b.y+48,182,35},"Masaüstünü göster",SHOW_ALL,0,false);
        button((Box){b.x+8,b.y+88,182,35},"Kişiselleştir",LAUNCH,PREFS,false);
    }
    if (message[0]) {
        int w=min(width-30,measure(NORMAL,message)+36);
        Box b={(width-w)/2,height-BAR-58,w,42};
        roundbox(b,10,NAVY,245);
        center(b,NORMAL,WHITE,message);
    }
    hovered=target();
}

static void toggle_menu(void)
{
    popup=popup==LAUNCHER ? NONE : LAUNCHER;
    search[0]=0;
    pick=0;
    trace(popup ? "menu" : "dismiss",-1);
}

static void minimize(int id)
{
    windows[id].hidden=true;
    trace("minimize",id);
    dirty=true;
}

static void show_all(void)
{
    bool hide=front()!=-1;
    for (int i=0; i<count; i++) windows[stack[i]].hidden=hide;
    popup=NONE;
    dirty=true;
}

static void click(Hit item)
{
    static long long first;
    static Hit last;
    long long t=millis();
    bool twice=first && t-first<550 && last.action==item.action &&
        last.arg==item.arg && last.app==item.app;
    first=twice ? 0 : t;
    last=item;
    int id=item.app, a=item.arg;
    if (id>=0 && !windows[id].open) return;
    if (id>=0) focus(id);
    if (item.action==SEARCH) return;
    if (item.action!=START && item.action!=CALENDAR) popup=NONE;
    selected=-1;
    switch (item.action) {
    case START: toggle_menu(); break;
    case STORAGE: if (id<0) open_storage(); else app_click(item,twice); break;
    case POWER: popup=SHUTDOWN; trace("power dialog",-1); break;
    case CONFIRM_POWER: power_off(); break;
    case CALENDAR: popup=popup==DATE ? NONE : DATE; break;
    case SHOW_ALL: show_all(); break;
    case TO_SHELL: leave(); break;
    case SHORTCUT: selected=a; if (twice) launch(a); break;
    case LAUNCH: launch(a); break;
    case PIN: if (front()==a) minimize(a); else launch(a); break;
    case MINIMIZE: minimize(id); break;
    case MAXIMIZE: maximize(id); break;
    case CLOSE: close_window(id); break;
    case MOVE:
    case RESIZE:
        if (twice && item.action==MOVE) { maximize(id); break; }
        if (!windows[id].full) {
            Box b=windows[id].box;
            drag=id;
            resizing=item.action==RESIZE;
            dx=mx-(resizing ? b.w : b.x);
            dy=my-(resizing ? b.h : b.y);
        }
        break;
    case SURFACE: case NOTHING: break;
    default: app_click(item,twice); break;
    }
}

void pointer_event(int buttons)
{
    static int prev;
    int pressed=buttons & ~prev, idx=target();
    if (buttons!=prev || idx!=hovered) dirty=true;
    if (pressed&2) {
        if (idx<0 || hits[idx].action==SHORTCUT) {
            menu_x=min(width-206,mx);
            menu_y=min(height-BAR-140,my);
            popup=CONTEXT;
        } else popup=NONE;
    } else if (pressed&1) {
        if (idx>=0) click(hits[idx]);
        else { popup=NONE; selected=-1; }
    } else if (drag>=0) {
        Box *b=&windows[drag].box;
        if (resizing) {
            b->w=clamp(mx-dx,drag==CALC ? 288 : drag==LINUX_APP ? 544 : 450,width-b->x);
            b->h=clamp(my-dy,drag==CALC ? 348 : 320,height-BAR-b->y);
        } else {
            b->x=clamp(mx-dx,0,width-b->w);
            b->y=clamp(my-dy,0,height-BAR-b->h);
        }
        dirty=true;
        if (!(buttons&1)) {
            trace(resizing?"resize":"move",drag);
            drag=-1;
        }
    }
    bool over=idx>=0 && hits[idx].app==LINUX_APP && hits[idx].action==SURFACE && drag<0 && !popup;
    way_pointer(over,buttons);
    prev=buttons;
}

void key_event(int code)
{
    dirty=true;
    int id=front();
    if (popup==SHUTDOWN) {
        if (code==27) popup=NONE;
        return;
    }
    if (code==17 || code==F12) { leave(); return; }
    if (code==MENU) { toggle_menu(); return; }
    if (code==27) {
        if (!popup && (id==NOTES || id==FILES)) doc_key(id,code);
        popup=NONE;
        selected=-1;
        return;
    }
    if (popup==LAUNCHER) {
        int len=strlen(search);
        if (code=='\n' && match(pick)) { launch(pick); return; }
        if (code=='\b' && len) search[len-1]=0;
        if (code>=32 && code<=126 && len<25) {
            search[len]=code;
            search[len+1]=0;
        }
        int step=code==UP?-1:1;
        if (code!=UP && code!=DOWN && code!='\t') pick=APPS-1;
        for (int i=0; i<APPS; i++) {
            pick=(pick+step+APPS)%APPS;
            if (match(pick)) break;
        }
        return;
    }
    popup=NONE;
    if (code==SWITCH || code=='\t') {
        int next=-1;
        for (int i=0; i<count; i++)
            if (!windows[stack[i]].hidden) { next=stack[i]; break; }
        if (next>=0) focus(next);
        else if (count) focus(stack[count-1]);
        return;
    }
    if (code==4) { show_all(); return; }
    if (code==20) { launch(TERM); return; }
    if (code==5) { launch(FILES); return; }
    if (code==14) { launch(NOTES); return; }
    if (id>=0) {
        if (code==QUIT || code==23) close_window(id);
        else app_key(id,code);
    } else if (code>='1' && code<'1'+APPS) launch(code-'1');
    else if (code=='\n') launch(selected<0 ? TERM : selected);
    else if (code==DOWN || code==UP)
        selected=selected<0 ? 0 : (selected+(code==UP ? APPS-1 : 1))%APPS;
}

void desktop_tick(void)
{
    if (message[0] && millis()>hide_message) {
        message[0]=0;
        dirty=true;
    }
    static time_t minute;
    time_t t=time(NULL)/60;
    if (t!=minute) { minute=t; dirty=true; }
}
