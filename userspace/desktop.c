/* SPDX-License-Identifier: EUPL-1.2 */
/* REaOS live desktop. Reuses the kernel splash artwork, console font and fbdev ABI. */
#include <dirent.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/utsname.h>
#include <termios.h>
#include <unistd.h>
#include "../include/uapi/fb.h"
#include "../kernel/tty/font_spleen.h"
#include "../kernel/tty/orchid_rle.h"

#define KDSETMODE 0x4B3A
#define INK  0x0B1424
#define MINT 0x58E1C5
#define TEXT 0xF1F6FF
#define DIM  0x9DB1CD

static uint8_t *pixels;
static int width, height, stride, bytes_per_pixel;

static void rect(int x, int y, int w, int h, uint32_t rgb)
{
    if (x < 0 || y < 0 || x+w > width || y+h > height) return;
    for (int j = y; j < y+h; ++j) {
        uint8_t *dst = pixels + (size_t)j * stride + x*bytes_per_pixel;
        for (int i = 0; i < w; ++i) {
            *dst++ = rgb;
            *dst++ = rgb >> 8;
            *dst++ = rgb >> 16;
            if (bytes_per_pixel == 4) *dst++ = 255;
        }
    }
}

static void label(int x, int y, int scale, uint32_t rgb, const char *text)
{
    const unsigned char *s = (const unsigned char *)text;
    while (*s && x + 8*scale <= width) {
        unsigned cp = *s++;
        if (cp >= 0xc2 && cp <= 0xdf && (*s & 0xc0) == 0x80)
            cp = ((cp & 31) << 6) | (*s++ & 63);
        const uint8_t *g = spleen_lookup(cp);
        for (int r = 0; r < 16; r++)
            for (int k = 0; k < 8; k++)
                if (g[r] & (0x80 >> k))
                    rect(x+k*scale, y+r*scale, scale, scale, rgb);
        x += 8*scale;
    }
}

static void flower(int x, int y)
{
    const uint32_t palette[] = {0, 0x1CBDA8, 0xFFF5E5, 0xD20B66};
    int at = 0;
    for (size_t i = 0; i < sizeof ORCHID_RLE; ++i) {
        int colour = ORCHID_RLE[i] >> 6;
        int count = (ORCHID_RLE[i] & 63) + 1;
        for (int n = 0; n < count; n++, at++)
            if (colour)
                rect(x + at % ORCHID_SIZE, y + at / ORCHID_SIZE, 1, 1, palette[colour]);
    }
}

static void draw(int page)
{
    int x = width/2 - 310, y = height/2 - 140;
    rect(0, 0, width, height, INK);
    label(30, 24, 1, MINT, "REaOS    /    Masaüstü");
    label(width-158, 24, 1, DIM, "CANLI OTURUM");
    rect(30, 58, width-60, 1, 0x233550);
    flower(x, y);
    x += 310;
    if (page == 0) {
        label(x, y, 4, TEXT, "REaOS");
        label(x, y+75, 1, MINT, "Xarıbülbül    /    Karabağ");
        const char *items[] = {"Terminal", "Sistem bilgisi", "Programlar"};
        for (int i = 0; i < 3; i++) {
            int row = y+121+i*51;
            rect(x, row, 292, 42, i ? 0x192941 : 0x174A50);
            label(x+14, row+13, 1, MINT, (const char *[]){"1","2","3"}[i]);
            label(x+46, row+13, 1, TEXT, items[i]);
        }
    } else if (page == 2) {
        struct utsname u;
        label(x, y, 2, TEXT, "Sistem bilgisi");
        if (uname(&u) == 0) {
            label(x, y+64, 1, MINT, "ÇEKİRDEK");
            label(x, y+92, 1, TEXT, u.sysname);
            label(x, y+120, 1, TEXT, u.release);
            label(x, y+148, 1, TEXT, u.machine);
            label(x, y+184, 1, DIM, u.version);
        }
    } else {
        label(x, y, 2, TEXT, "Programlar");
        label(x, y+50, 1, MINT, "/bin");
        DIR *bin = opendir("/bin");
        if (bin) {
            struct dirent *item;
            int row = y+80;
            while ((item = readdir(bin)) && row < y+270) {
                if (item->d_name[0] == '.') continue;
                label(x, row, 1, TEXT, item->d_name);
                row += 26;
            }
            closedir(bin);
        }
    }
    rect(30, height-59, width-60, 1, 0x233550);
    label(30, height-38, 1, DIM, page ? "0   Ana ekran       1   Terminal" :
          "1 / 2 / 3   Seçim yap       Enter   Terminal");
}

int main(void)
{
    struct fb_fix_screeninfo f;
    struct fb_var_screeninfo v;
    struct termios saved, mode;
    int fd = open("/dev/fb0", O_RDWR);
    if (fd < 0 || ioctl(fd, FBIOGET_FSCREENINFO, &f) || ioctl(fd, FBIOGET_VSCREENINFO, &v)) {
        perror("desktop: fb0"); return 1;
    }
    if ((v.bits_per_pixel != 32 && v.bits_per_pixel != 24) || v.xres < 640 || v.yres < 480 || v.xres > 8192
        || v.yres > 8192 || f.line_length < v.xres * (v.bits_per_pixel / 8)
        || (uint64_t)f.line_length * v.yres > f.smem_len) {
        fprintf(stderr, "desktop: unsupported %ux%ux%u, stride %u, memory %u\n",
                v.xres, v.yres, v.bits_per_pixel, f.line_length, f.smem_len);
        return 1;
    }
    if (tcgetattr(0, &saved)) { perror("desktop: tty"); return 1; }
    width = v.xres;
    height = v.yres;
    stride = f.line_length;
    bytes_per_pixel = v.bits_per_pixel / 8;
    pixels = mmap(NULL, f.smem_len, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (pixels == MAP_FAILED) { perror("desktop: mmap"); return 1; }
    if (ioctl(0, KDSETMODE, 1L)) { perror("desktop: KDSETMODE"); return 1; }
    mode = saved;
    mode.c_lflag &= ~(ICANON | ECHO | ISIG);
    mode.c_cc[VMIN] = 1;
    mode.c_cc[VTIME] = 0;
    if (tcsetattr(0, TCSANOW, &mode) == 0) {
        int page = 0;
        for (;;) {
            draw(page);
            printf("REaOS desktop %d\n", page);
            fflush(stdout);
            char key;
            if (read(0, &key, 1) != 1 || key == '1' || key == '\n' || key == '\r') break;
            if (key == '0' || key == '2' || key == '3') page = key-'0';
        }
        tcsetattr(0, TCSANOW, &saved);
    } else perror("desktop: tcsetattr");
    ioctl(0, KDSETMODE, 0L);
    munmap(pixels, f.smem_len);
    close(fd);
    return 0;
}
