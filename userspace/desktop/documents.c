/* SPDX-License-Identifier: EUPL-1.2 */
/* File browser and session notes. Never execute a filename as a shell command. */
#include "ui.h"
#include <dirent.h>
#include <errno.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

#define LIMIT 16384
#define MAX_FILES 512
#define NOTE "/root/Not.txt"
static const char *const locations[]={"/root","/","/bin","/etc","/tmp"};
static char folder[512]="/root";
static struct entry {
    char name[256];
    mode_t mode;
    long long size;
} files[MAX_FILES];
static int items, selected, top, rows;
static bool truncated;

static char document[LIMIT+1], path[1024]=NOTE;
static bool edited, readonly, naming;
static char filename[40];
static int cursor, length, start, cols, visible;

static int compare(const void *a, const void *b)
{
    const struct entry *x=a, *y=b;
    int diff=!!S_ISDIR(y->mode)-!!S_ISDIR(x->mode);
    return diff ? diff : strcmp(x->name,y->name);
}

static void browse(const char *dir)
{
    DIR *d=opendir(dir);
    if (!d) { toast("Klasör açılamadı"); return; }
    if (dir!=folder) snprintf(folder,sizeof folder,"%s",dir);
    struct dirent *e;
    items=selected=top=0;
    truncated=false;
    while ((e=readdir(d))) {
        if (!strcmp(e->d_name,".") || !strcmp(e->d_name,"..")) continue;
        if (items==MAX_FILES) { truncated=true; break; }
        struct entry *f=&files[items++];
        snprintf(f->name,sizeof f->name,"%s",e->d_name);
        struct stat st={0};
        char full[1024];
        snprintf(full,sizeof full,"%s/%s",folder,e->d_name);
        lstat(full,&st);
        f->mode=st.st_mode;
        f->size=st.st_size;
    }
    closedir(d);
    qsort(files,items,sizeof *files,compare);
}

static void parent(void)
{
    char tmp[sizeof folder];
    strcpy(tmp,folder);
    char *slash=strrchr(tmp,'/');
    if (slash) { if (slash==tmp) slash++; *slash=0; }
    browse(tmp);
}

static bool personal(const char *dir)
{
    return !strcmp(dir,"/root") || !strncmp(dir,"/root/",6) ||
           !strcmp(dir,"/tmp") || !strncmp(dir,"/tmp/",5);
}

static void create_folder(void)
{
    if (!personal(folder)) {
        toast("Ev veya geçici klasörünü kullanın"); return;
    }
    char tmp[1024];
    for (int n=1; n<1000; n++) {
        snprintf(tmp,sizeof tmp,"%s/Klasor-%d",folder,n);
        if (mkdir(tmp,0755)==0) {
            browse(folder);
            toast("Klasör oluşturuldu");
            puts("desktop: mkdir ok");
            fflush(stdout);
            return;
        }
        if (errno!=EEXIST) break;
    }
    toast("Klasör oluşturulamadı");
}

bool save_notes(void)
{
    if (readonly || !edited) return true;
    char tmp[1080];
    snprintf(tmp,sizeof tmp,"%s.XXXXXX",path);
    int fd=mkstemp(tmp);
    if (fd>=0) {
        bool ok=write(fd,document,length)==length;
        if (close(fd)==0 && ok && rename(tmp,path)==0) {
            edited=false;
            if (windows[FILES].open) browse(folder);
            toast("Not bu oturum için kaydedildi");
            printf("desktop: saved %d bytes\n",length);
            fflush(stdout);
            return true;
        }
        unlink(tmp);
    }
    toast("Not kaydedilemedi. Pencere açık kaldı.");
    return false;
}

static void load(const char *file)
{
    if (!save_notes()) return;
    naming=false;
    const char *ext=strrchr(file,'.');
    bool note=personal(file) && ext && !strcmp(ext,".txt") && strcmp(file,"/root/Baslangic.txt");
    int fd=open(file,O_RDONLY|O_NONBLOCK|O_NOFOLLOW);
    if (fd<0 && !(!strcmp(file,NOTE) && errno==ENOENT)) { toast("Dosya açılamadı"); return; }
    char tmp[LIMIT+1];
    int n=0;
    if (fd>=0) {
        while (n<=LIMIT) {
            int got=read(fd,tmp+n,sizeof tmp-n);
            if (!got) break;
            if (got<0) { n=-1; break; }
            n+=got;
        }
        close(fd);
    }
    if (n<0 || n>LIMIT || memchr(tmp,0,n)) {
        toast("Yalnızca 16 KiB'a kadar metin dosyaları açılır");
        return;
    }
    memcpy(document,tmp,n);
    document[n]=0;
    length=n;
    cursor=note ? n : 0;
    start=0;
    readonly=!note;
    snprintf(path,sizeof path,"%s",file);
    printf("desktop: %s %d bytes\n",note ? "text" : "preview",n);
    fflush(stdout);
}

/* Names typed here are one component only. O_EXCL prevents a new note
 * from silently replacing an existing one. */
static void new_note(void)
{
    if (!filename[0]) { toast("Bir dosya adı yazın"); return; }
    if (!save_notes()) return;
    const char *dir=windows[FILES].open && personal(folder) ? folder : "/root";
    char full[640];
    snprintf(full,sizeof full,"%s/%s.txt",dir,filename);
    int fd=open(full,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW,0600);
    if (fd<0) {
        toast(errno==EEXIST ? "Bu ad kullanılıyor" : "Dosya oluşturulamadı");
        return;
    }
    close(fd);
    load(full);
    if (windows[FILES].open) browse(folder);
    puts("desktop: new note");
    fflush(stdout);
}

static void activate(void)
{
    if (!items) return;
    const struct entry *f=&files[selected];
    char full[1024];
    snprintf(full,sizeof full,"%s%s%s",folder,strcmp(folder,"/")?"/":"",f->name);
    if (S_ISDIR(f->mode)) {
        if (strlen(full)>=sizeof folder) toast("Klasör yolu çok uzun");
        else browse(full);
    } else if (!S_ISREG(f->mode)) toast("Özel dosyalar açılamaz");
    else if (!strcmp(full,"/bin/uname")) { launch(TERM); term_command("uname -a"); }
    else if (!strcmp(full,"/bin/sh")) launch(TERM);
    else if (f->mode & 0111) toast("Bu programı terminalden çalıştırın");
    else {
        launch(NOTES);
        load(full);
    }
}

static void draw_files(Box b)
{
    const char *labels[]={"Ev","Kök","Programlar","Ayar dosyaları","Geçici"};
    int left=b.x+138, right=b.x+b.w, bottom=b.y+b.h;
    rect((Box){b.x,b.y,126,b.h},PAPER);
    text(b.x+14,b.y+15,SMALL,DIM,"KONUMLAR");
    for (int i=0; i<5; i++) {
        Box item={b.x+6,b.y+44+39*i,114,35};
        if (!strcmp(folder,locations[i]) || hover(item)) roundbox(item,7,ICE,255);
        text(item.x+11,item.y+10,SMALL,!strcmp(folder,locations[i]) ? BLUE : INK,labels[i]);
        hit(item,LOCATION,i);
    }
    button((Box){left,b.y+9,60,32},"Üst",LOCATION,-1,false);
    limited(left+71,b.y+16,BOLD,INK,folder,right-left-198);
    button((Box){right-118,b.y+9,106,32},"+ Klasör",CREATE,0,false);
    text(left+8,b.y+56,SMALL,DIM,"AD");
    text(right-96,b.y+56,SMALL,DIM,"TÜR / BOYUT");
    rect((Box){left,b.y+78,right-left-12,1},HAIR);
    rows=(b.h-118)/33;
    top=clamp(top,0,max(0,items-rows));
    for (int i=top; i<min(items,top+rows); i++) {
        struct entry *f=&files[i];
        Box row={left,b.y+83+(i-top)*33,right-left-10,32};
        bool directory=S_ISDIR(f->mode), program=S_ISREG(f->mode) && (f->mode&0111);
        if (i==selected || hover(row)) roundbox(row,6,i==selected ? ICE : PAPER,255);
        icon(directory ? FILES : program ? TERM : NOTES,row.x+6,row.y+4,24);
        limited(row.x+38,row.y+7,NORMAL,INK,f->name,row.w-136);
        char info[32];
        snprintf(info,sizeof info,"%lld B",f->size);
        text(right-96,row.y+8,SMALL,DIM,directory?"Klasör":program?"Program":info);
        hit(row,ENTRY,i);
    }
    if (!items) text(left+6,b.y+98,NORMAL,DIM,"Bu klasör boş");
    char status[64];
    snprintf(status,sizeof status,"%d%s öğe",items,truncated ? "+" : "");
    text(left+5,bottom-25,SMALL,DIM,status);
    if (items>rows) {
        button((Box){right-157,bottom-33,64,27},"Önceki",SCROLL,-1,false);
        button((Box){right-85,bottom-33,64,27},"Sonraki",SCROLL,1,false);
    }
}

static int next(int at)
{
    if (at>=length) return length;
    const char *s=document+at;
    decode(&s);
    return s-document;
}

static int back(int at)
{
    if (!at) return 0;
    do at--; while (at && (document[at]&0xc0)==0x80);
    return at;
}

static void point(int at, int *x, int *y)
{
    *x=*y=0;
    for (int i=0; i<at; i=next(i)) {
        if (document[i]=='\n' || ++*x>=cols) { *x=0; (*y)++; }
    }
}

static int position(int x, int y)
{
    int row=0, col=0, i=0;
    while (i<length) {
        if (row>=y && (col>=x || document[i]=='\n' || col==cols-1)) break;
        if (document[i]=='\n' || ++col>=cols) { col=0; row++; }
        i=next(i);
    }
    return i;
}

static void draw_notes(Box b)
{
    int bottom=b.y+b.h;
    rect((Box){b.x,b.y,b.w,48},PAPER);
    if (naming) {
        char prompt[64];
        snprintf(prompt,sizeof prompt,"%s_.txt",filename);
        roundbox((Box){b.x+10,b.y+7,b.w-232,34},7,WHITE,255);
        limited(b.x+17,b.y+14,NORMAL,BLUE,prompt,b.w-248);
        button((Box){b.x+b.w-212,b.y+8,74,32},"Vazgeç",TYPE,-3,false);
        button((Box){b.x+b.w-130,b.y+8,116,32},"Oluştur",TYPE,-4,true);
    } else {
        limited(b.x+16,b.y+14,NORMAL,INK,path,b.w-235);
        button((Box){b.x+b.w-212,b.y+8,74,32},"+ Yeni",TYPE,-2,false);
    }
    if (!naming) {
        if (readonly) button((Box){b.x+b.w-130,b.y+8,116,32},"Notuma dön",TYPE,-1,false);
        else button((Box){b.x+b.w-130,b.y+8,116,32},"Kaydet",SAVE,0,true);
    }
    cols=(b.w-36)/8;
    visible=(b.h-96)/19;
    int cx,cy;
    point(cursor,&cx,&cy);
    start=clamp(start,max(0,cy-visible+1),cy);
    int x=0,y=0;
    const char *s=document;
    while (*s && y<start+visible) {
        int cp=decode(&s);
        if (y>=start && cp!='\n')
            mono(b.x+17+x*8,b.y+59+(y-start)*19,cp=='\t'?' ':cp,INK);
        if (cp=='\n' || ++x>=cols) { x=0; y++; }
    }
    if (!readonly && !naming)
        rect((Box){b.x+17+cx*8,b.y+59+(cy-start)*19,2,17},BLUE);
    hit((Box){b.x+17,b.y+59,cols*8,visible*19},TYPE,0);
    rect((Box){b.x,bottom-32,b.w,32},PAPER);
    text(b.x+16,bottom-24,SMALL,DIM,readonly?"Salt okunur":
         edited?"Değiştirildi   /   Ctrl+S ile kaydet":"Canlı oturum   /   RAM");
    char status[64];
    snprintf(status,sizeof status,"Satır %d   Sütun %d",cy+1,cx+1);
    text(b.x+b.w-163,bottom-24,SMALL,DIM,status);
}

void doc_open(int id)
{
    if (id==FILES) browse(folder);
    else load(NOTE);
}

void doc_draw(int id, Box box)
{
    if (id==FILES) draw_files(box);
    else draw_notes(box);
}

void doc_click(Hit item, bool twice)
{
    int a=item.arg;
    switch (item.action) {
    case LOCATION: if (a<0) parent(); else browse(locations[a]); break;
    case ENTRY: if (a<items) { selected=a; if (twice) activate(); } break;
    case SCROLL: top=clamp(top+a*rows,0,max(0,items-rows)); selected=top; break;
    case CREATE: create_folder(); break;
    case SAVE: save_notes(); break;
    case TYPE:
        if (a==-4) new_note();
        else if (a==-3) naming=false;
        else if (a==-2) { naming=true; filename[0]=0; }
        else if (a==-1) load(NOTE);
        else cursor=position((mx-item.box.x)/8,start+(my-item.box.y)/19);
        break;
    default: break;
    }
}

void doc_key(int id, int code)
{
    if (id==FILES) {
        if (code=='\n') activate();
        else if (code=='\b') parent();
        else if (items) {
            int delta=(code==UP?-1:code==DOWN?1:code==PGUP?-rows:code==PGDOWN?rows:0);
            selected=clamp(selected+delta,0,items-1);
            top=clamp(top,max(0,selected-rows+1),selected);
        }
        return;
    }
    if (naming) {
        int n=strlen(filename);
        if (code==27) naming=false;
        else if (code=='\n') new_note();
        else if (code=='\b' && n) {
            do n--; while (n && (filename[n]&0xc0)==0x80);
            filename[n]=0;
        } else if (n<30 && code>=32 && code<=255 && code!='/' && code!='.' && code!='\\') {
            filename[n]=code;
            filename[n+1]=0;
        }
        return;
    }
    int x,y;
    point(cursor,&x,&y);
    if (code==LEFT) cursor=back(cursor);
    else if (code==RIGHT) cursor=next(cursor);
    else if (code==HOME) cursor=position(0,y);
    else if (code==END) cursor=position(cols,y);
    else if (code==UP || code==DOWN || code==PGUP || code==PGDOWN)
        cursor=position(x,max(0,y+(code==UP?-1:code==DOWN?1:code==PGUP?-visible:visible)));
    else if (!readonly) {
        if (code==19) save_notes();
        else if ((code=='\b' && cursor) || (code==DEL && cursor<length)) {
            int from=code==DEL?next(cursor):cursor;
            if (code=='\b') cursor=back(cursor);
            memmove(document+cursor,document+from,length-from+1);
            length-=from-cursor;
            edited=true;
        } else if (code=='\n' || (code>=32 && code<=255)) {
            if (length>=LIMIT) { toast("16 KiB not sınırı"); return; }
            memmove(document+cursor+1,document+cursor,length-cursor+1);
            document[cursor++]=code;
            length++;
            edited=true;
        }
    }
}
