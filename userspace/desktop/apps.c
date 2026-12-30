/* SPDX-License-Identifier: EUPL-1.2 */
#include "ui.h"
#include <fcntl.h>
#include <dirent.h>
#include <math.h>
#include <stdlib.h>
#include <sys/utsname.h>
#include <unistd.h>

static bool storage_page;
static struct utsname info;
static double total;
static int operation;
static char display[64]="0";
static bool replace=true;

static void reset(void)
{
    operation=0;
    total=0;
    strcpy(display,"0");
    replace=true;
}

static void calculate(int c)
{
    if (c=='C' || c=='c') { reset(); return; }
    if (c=='\n') c='=';
    if (c==',') c='.';
    if (c=='\b' || c=='<') {
        if (!replace && strlen(display)>1) display[strlen(display)-1]=0;
        else strcpy(display,"0");
        return;
    }
    if ((c>='0' && c<='9') || c=='.') {
        if (replace) strcpy(display,"0");
        replace=false;
        if (strlen(display)>=14 || (c=='.' && strchr(display,'.'))) return;
        if (!strcmp(display,"0") && c!='.') display[0]=0;
        size_t n=strlen(display);
        display[n]=c;
        display[n+1]=0;
        return;
    }
    if (c<=0 || c>127 || !strchr("+-*/=%",c)) return;
    double value=strtod(display,NULL);
    if (c=='%') {
        snprintf(display,sizeof display,"%.10g",value/100);
        replace=true;
        return;
    }
    if (replace && operation && c!='=') { operation=c; return; }
    if (!operation) total=value;
    else if (operation=='+') total+=value;
    else if (operation=='-') total-=value;
    else if (operation=='*') total*=value;
    else if (operation=='/' && value!=0) total/=value;
    else { reset(); toast("Sıfıra bölünemez"); return; }
    if (!isfinite(total)) { reset(); toast("Sayı sınırı aşıldı"); return; }
    snprintf(display,sizeof display,"%.10g",total);
    replace=true;
    operation=c=='=' ? 0 : c;
}

static void draw_calc(Box b)
{
    static const char keys[]="C<%/789*456-123+00.=";
    rect(b,PAPER);
    Box result={b.x+12,b.y+12,b.w-24,58};
    roundbox(result,8,WHITE,255);
    char op[2]={operation,0};
    text(result.x+10,result.y+19,BOLD,BLUE,op);
    text(result.x+result.w-15-measure(LARGE,display),result.y+16,LARGE,INK,display);
    int w=(b.w-20)/4,h=(b.h-88)/5;
    for (int i=0; i<20; i++) {
        if (i==17) continue;
        Box k={b.x+12+i%4*w,b.y+80+i/4*h,w*(i==16 ? 2 : 1)-5,h-5};
        char label[2]={keys[i],0};
        button(k,label,DIGIT,keys[i],i%4==3);
    }
}

void open_storage(void)
{
    launch(PREFS);
    storage_page=true;
    puts("desktop: storage view");
    fflush(stdout);
}

static void draw_settings(Box b)
{
    if (storage_page) { draw_storage(b); return; }
    text(b.x+22,b.y+17,BOLD,INK,"Masaüstü arka planı");
    const char *wall[]={"786143.jpg","Gece","Petrol"};
    int w=(b.w-39)/3;
    for (int i=0; i<3; i++)
        button((Box){b.x+22+i*w,b.y+48,w-8,39},wall[i],BACKDROP,i,background==i);
    rect((Box){b.x+22,b.y+109,b.w-44,1},HAIR);
    text(b.x+22,b.y+134,NORMAL,INK,"Masaüstü simgeleri");
    button((Box){b.x+b.w-140,b.y+125,116,35},show_icons?"Gösteriliyor":"Gizli",SHOW_ICONS,0,show_icons);
    text(b.x+22,b.y+192,NORMAL,INK,"Klavye düzeni");
    button((Box){b.x+b.w-240,b.y+183,102,35},"Türkçe Q",KEYMAP,1,layout==1);
    button((Box){b.x+b.w-129,b.y+183,105,35},"ABD",KEYMAP,0,layout==0);
    rect((Box){b.x+22,b.y+230,b.w-44,1},HAIR);
    text(b.x+22,b.y+246,SMALL,DIM,persistent?"Ayarlar Ev diskine kaydedilir.":"Ayarlar geçici bellekte tutulur.");
    button((Box){b.x+b.w-140,b.y+239,116,31},"Depolama",STORAGE,1,false);
}

/* Snapshot /proc on demand so a redraw while dragging doesn't reread every
 * process. No signal controls on this live session's privileged process list. */
static struct { int pid; char name[48]; } processes[128];
static int nproc, page;
static char memory[100];
static bool tasks;

static void snapshot(void)
{
    nproc=0;
    DIR *dir=opendir("/proc");
    if (dir) {
        struct dirent *e;
        while (nproc<128 && (e=readdir(dir))) {
            if (e->d_name[0]<'0' || e->d_name[0]>'9') continue;
            int pid=atoi(e->d_name);
            char file[64];
            snprintf(file,sizeof file,"/proc/%d/comm",pid);
            FILE *f=fopen(file,"r");
            if (!f) continue;
            char *s=processes[nproc].name;
            if (fgets(s,sizeof processes[0].name,f)) {
                s[strcspn(s,"\n")]=0;
                processes[nproc++].pid=pid;
            }
            fclose(f);
        }
        closedir(dir);
    }
    FILE *f=fopen("/proc/meminfo","r");
    strcpy(memory,"Bellek bilgisi yok");
    if (f) {
        char buf[256];
        unsigned long kb, avail;
        size_t n=fread(buf,1,sizeof buf-1,f);
        buf[n]=0;
        if (sscanf(buf,"MemTotal: %lu kB\nMemFree: %*u kB\nMemAvailable: %lu",&kb,&avail)==2)
            snprintf(memory,sizeof memory,"%lu MiB RAM   /   %lu MiB kullanılabilir",kb/1024,avail/1024);
        fclose(f);
    }
    page=0;
    printf("desktop: processes %d\n",nproc);
    fflush(stdout);
}

static void draw_tasks(Box b)
{
    text(b.x+18,b.y+18,BOLD,INK,"Süreçler");
    button((Box){b.x+b.w-222,b.y+10,92,32},"Yenile",PROCESSES,1,false);
    button((Box){b.x+b.w-120,b.y+10,100,32},"Sistem",PROCESSES,0,true);
    text(b.x+18,b.y+53,NORMAL,BLUE,memory);
    rect((Box){b.x+16,b.y+84,b.w-32,1},HAIR);
    int rows=(b.h-138)/23;
    page=clamp(page,0,max(0,(nproc-1)/rows));
    for (int i=0; i<rows && i+page*rows<nproc; i++) {
        int j=i+page*rows;
        char number[32];
        snprintf(number,sizeof number,"%d",processes[j].pid);
        text(b.x+20,b.y+94+i*23,SMALL,DIM,number);
        limited(b.x+98,b.y+94+i*23,NORMAL,INK,processes[j].name,b.w-125);
    }
    if (nproc>rows) {
        button((Box){b.x+18,b.y+b.h-39,84,30},"Önceki",PROCESSES,-1,false);
        button((Box){b.x+114,b.y+b.h-39,84,30},"Sonraki",PROCESSES,2,false);
    }
}

static void draw_system(Box b)
{
    if (tasks) { draw_tasks(b); return; }
    Box hero={b.x+16,b.y+14,b.w-32,83};
    roundbox(hero,11,NAVY,255);
    icon(ORCHID,hero.x+17,hero.y+17,48);
    text(hero.x+82,hero.y+16,LARGE,WHITE,"REaOS");
    text(hero.x+82,hero.y+47,NORMAL,MINT,"Xarıbülbül   /   Karabağ");
    button((Box){b.x+b.w-136,b.y+38,103,35},"Süreçler",PROCESSES,1,false);
    char resolution[48];
    snprintf(resolution,sizeof resolution,"%d × %d   /   %d bit",width,height,depth);
    const char *labels[]={"Çekirdek","Mimari","Ekran","Oturum","Derleme"};
    const char *values[]={info.release,info.machine,resolution,persistent ? "Kalıcı   /   ext3" : "Geçici   /   RAM",info.version};
    for (int i=0; i<5; i++) {
        int y=b.y+116+31*i;
        text(b.x+24,y,SMALL,DIM,labels[i]);
        limited(b.x+128,y,SMALL,INK,values[i],b.w-145);
    }
}

void app_open(int id)
{
    if (id==LINUX_APP) way_open();
    if (id==TERM) term_start();
    if (id==NOTES || id==FILES) doc_open(id);
    if (id==SYSTEM) { uname(&info); tasks=false; }
    if (id==CALC) reset();
    if (id==PREFS) storage_page=false;
}

void app_draw(int id, Box b)
{
    switch (id) {
    case FILES: case NOTES: doc_draw(id,b); break;
    case LINUX_APP: way_draw(b); break;
    case TERM: term_draw(b); break;
    case SYSTEM: draw_system(b); break;
    case CALC: draw_calc(b); break;
    case PREFS: draw_settings(b); break;
    }
}

void app_click(Hit item, bool twice)
{
    switch (item.action) {
    case PROCESSES:
        if (!item.arg) tasks=false;
        else if (item.arg==1) { snapshot(); tasks=true; }
        else page+=item.arg<0 ? -1 : 1;
        break;
    case DIGIT: calculate(item.arg); break;
    case BACKDROP: background=item.arg; save_preferences(); break;
    case SHOW_ICONS: show_icons=!show_icons; save_preferences(); break;
    case KEYMAP: if (change_layout(item.arg)) save_preferences(); break;
    case STORAGE: storage_page=item.arg; break;
    case BROWSE_HOME: browse_home(); break;
    case FLUSH_HOME:
        if (save_notes()) toast(sync_home()?"Disk güncel":"Diske yazılamadı");
        break;
    default: doc_click(item,twice); break;
    }
}

void app_key(int id, int code)
{
    if (id==LINUX_APP) way_key(code);
    else if (id==TERM) term_key(code);
    else if (id==CALC) calculate(code);
    else if (id==NOTES || id==FILES) doc_key(id,code);
}

bool app_close(int id)
{
    if (id==LINUX_APP) way_stop();
    if (id==TERM) term_stop();
    if (id==NOTES) return save_notes();
    return true;
}
