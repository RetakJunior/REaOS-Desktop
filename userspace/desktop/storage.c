/* SPDX-License-Identifier: EUPL-1.2 */
#define _GNU_SOURCE
#include "ui.h"
#include <sys/statvfs.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <sys/statfs.h>
#include <sys/stat.h>
#include <unistd.h>

#define PREF_FILE "/root/.reaos-desktop"
#define KEYMAP_PATH "/sys/kernel/keymap"

bool persistent;
int layout;

bool on_disk(const char *path)
{
    return persistent && (!strcmp(path,"/root") || !strncmp(path,"/root/",6));
}

/* syncfs reports errors from both the journal and the block device. */
bool sync_home(void)
{
    if (!persistent) return true;
    int fd=open("/root",O_RDONLY|O_DIRECTORY|O_CLOEXEC);
    if (fd<0) return false;
    int rc=syncfs(fd);
    close(fd);
    return rc==0;
}

/* Never truncate a previous save. Commit the data before replacing the name,
 * then flush the directory update. A failed flush must not acknowledge a save. */
bool store_file(const char *name, const char *data, size_t len)
{
    char tmp[1080];
    int n=snprintf(tmp,sizeof tmp,"%s.XXXXXX",name);
    if (n<0 || (size_t)n>=sizeof tmp) return false;
    int fd=mkstemp(tmp);
    if (fd<0) return false;
    size_t done=0;
    while (done<len) {
        ssize_t rc=write(fd,data+done,len-done);
        if (rc<0 && errno==EINTR) continue;
        if (rc<=0) break;
        done+=rc;
    }
    bool ok=done==len && (!on_disk(name) || !fsync(fd));
    if (close(fd) || !ok || rename(tmp,name)) {
        unlink(tmp);
        return false;
    }
    return !on_disk(name) || sync_home();
}

bool change_layout(int desired)
{
    int fd=open(KEYMAP_PATH,O_WRONLY);
    bool ok=fd>=0 && write(fd,desired ? "tr" : "us",2)==2;
    if (fd>=0) close(fd);
    if (ok) {
        layout=desired;
        printf("desktop: keymap %s\n",layout ? "tr" : "us");
        fflush(stdout);
    } else toast("Klavye değiştirilemedi");
    return ok;
}

void load_preferences(void)
{
    struct statfs fs;
    persistent=!statfs("/root",&fs) && fs.f_type==0xef53 && !(fs.f_flags & ST_RDONLY);
    char c;
    int fd=open(KEYMAP_PATH,O_RDONLY);
    layout=fd>=0 && read(fd,&c,1)==1 && c=='t';
    if (fd>=0) close(fd);
    /* A bounded, versioned format. Reject incomplete records and special files. */
    fd=open(PREF_FILE,O_RDONLY|O_NONBLOCK|O_NOFOLLOW);
    if (fd>=0) {
        struct stat st;
        char v[32];
        if (!fstat(fd,&st) && S_ISREG(st.st_mode) && st.st_size==12 &&
            read(fd,v,sizeof v)==12 && !memcmp(v,"REaOS-1 ",8) &&
            v[8]>='0' && v[8]<='2' && (v[9]=='0' || v[9]=='1') &&
            (v[10]=='0' || v[10]=='1') && v[11]=='\n') {
            background=v[8]-'0';
            show_icons=v[9]=='1';
            if (layout!=v[10]-'0') change_layout(v[10]-'0');
        } else toast("Ayar dosyası okunamadı. Varsayılanlar kullanılıyor.");
        close(fd);
    }
    printf("desktop: storage=%s background=%d icons=%d keyboard=%s\n",
           persistent?"disk":"ram",background,show_icons,layout?"tr":"us");
    fflush(stdout);
}

void save_preferences(void)
{
    char v[32];
    int n=snprintf(v,sizeof v,"REaOS-1 %d%d%d\n",background,show_icons,layout);
    if (!store_file(PREF_FILE,v,n))
        toast("Ayar yalnız bu oturumda değişti. Kayıt başarısız.");
}

void draw_storage(Box b)
{
    int x=b.x+19, y=b.y+14, w=b.w-38;
    text(x,y,BOLD,INK,"Depolama");
    button((Box){x+w-110,y-4,110,30},"Görünüm",STORAGE,0,false);
    Box card={x,y+43,w,112};
    roundbox(card,11,NAVY,255);
    icon(FILES,x+16,y+56,32);
    text(x+61,y+55,BOLD,WHITE,persistent ? "REaOS Ev" : "Geçici oturum");
    text(x+61,y+78,SMALL,MINT,persistent ? "VirtIO   /   ext3   /   /root" : "RAM   /   /root");
    struct statfs fs;
    if (persistent && !statfs("/root",&fs) && fs.f_blocks && fs.f_bavail<=fs.f_blocks) {
        char value[96];
        uint64_t size=fs.f_blocks*fs.f_bsize, free=fs.f_bavail*fs.f_bsize;
        int fill=(w-36)*(size-free)/size;
        roundbox((Box){x+18,y+107,w-36,7},3,0x405676,255);
        roundbox((Box){x+18,y+107,fill,7},3,free<size/10 ? 0xFF9864 : MINT,255);
        snprintf(value,sizeof value,"%llu MiB boş   /   %llu MiB toplam",
                 (unsigned long long)(free>>20),(unsigned long long)(size>>20));
        text(x+17,y+124,NORMAL,WHITE,value);
    } else text(x+17,y+117,SMALL,WHITE,persistent ? "Alan bilgisi alınamadı" :
                "REaOS Ev diski bağlı değil.");
    text(x,y+172,SMALL,DIM,persistent ? "Ev klasörü ve ayarlar kapanıştan sonra korunur." :
         "Kapanışta dosyalar ve ayarlar kaybolur.");
    text(x,y+192,SMALL,DIM,"Geçici klasörü (/tmp) her açılışta sıfırlanır.");
    button((Box){x,y+220,166,34},"Ev klasörünü aç",BROWSE_HOME,0,true);
    if (persistent)
        button((Box){x+177,y+220,150,34},"Diske yaz",FLUSH_HOME,0,false);
}
