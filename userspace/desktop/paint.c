/* SPDX-License-Identifier: EUPL-1.2 */
/* Keep an unobscured copy of the scene. Only the mouse rectangle needs to
 * cross the fbdev mapping between repaints. */
#include "ui.h"
#include "../../include/uapi/fb.h"
#include "../../kernel/tty/font_spleen.h"
#include <sys/mman.h>
#include <sys/ioctl.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>

#define DATA "/usr/share/reaos/"
int width, height, depth, background;
static int stride;
static size_t mapping;
static uint8_t *pixels;
static uint32_t *canvas, *picture;
static struct glyph { uint8_t advance, mask[26][24]; } glyphs[4][384];
static uint32_t icons[APPS+1][16*16+24*24+32*32+48*48];

static bool asset(const char *path, void *buf, size_t size)
{
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    bool ok = fread(buf, 1, size, f) == size;
    fclose(f);
    return ok;
}

/* Cover without stretching. Decode rows in order to avoid retaining the
 * source JPEG's entire 1920 x 1200 RGB raster in the desktop process. */
static bool load_picture(void)
{
    FILE *f = fopen(DATA "wall.rgb", "rb");
    uint32_t size[2];
    if (!f) return false;
    bool ok = false;
    if (fread(size, sizeof size, 1, f) != 1 || !size[0] || !size[1] ||
        size[0] > 8192 || size[1] > 8192) goto done;
    int w = size[0], h = size[1];
    int sw = min(w, h*width/height), sh = min(h, w*height/width);
    int row = -1, sx = (w-sw)/2, sy = (h-sh)/2;
    uint8_t line[8192*3];
    for (int y=0; y<height; y++) {
        int target = sy + y*sh/height;
        while (row < target) {
            if (fread(line, 3, w, f) != (size_t)w) goto done;
            row++;
        }
        for (int x=0; x<width; x++) {
            const uint8_t *p = line + 3*(sx+x*sw/width);
            picture[y*width+x] = (p[0]<<16) | (p[1]<<8) | p[2];
        }
    }
    ok = true;
done:
    fclose(f);
    return ok;
}

bool graphics_open(void)
{
    struct fb_fix_screeninfo f;
    struct fb_var_screeninfo v;
    int fd = open("/dev/fb0", O_RDWR|O_CLOEXEC);
    if (fd < 0 || ioctl(fd, FBIOGET_FSCREENINFO, &f) || ioctl(fd, FBIOGET_VSCREENINFO, &v))
        return false;
    if ((v.bits_per_pixel != 32 && v.bits_per_pixel != 24) ||
        v.xres < 640 || v.yres < 480 || v.xres > 8192 || v.yres > 8192 ||
        f.line_length < v.xres * (v.bits_per_pixel / 8) ||
        (uint64_t)f.line_length * v.yres > f.smem_len) return false;
    width = v.xres;
    height = v.yres;
    depth = v.bits_per_pixel;
    stride = f.line_length;
    mapping = f.smem_len;
    pixels = mmap(NULL, mapping, PROT_READ|PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);
    if (pixels == MAP_FAILED) return false;
    size_t bytes = width*height*sizeof(*canvas);
    canvas = malloc(bytes);
    picture = malloc(bytes);
    if (!canvas || !picture || !asset(DATA "type.raw", glyphs, sizeof glyphs) ||
        !asset(DATA "icons.raw", icons, sizeof icons)) return false;
    if (!load_picture()) {
        free(picture);
        picture = NULL;
        background = 1;
    }
    return true;
}

void graphics_close(void)
{
    munmap(pixels, mapping);
    free(canvas);
    free(picture);
}

static uint32_t blend(uint32_t dst, uint32_t src, unsigned a)
{
    if (a == 255) return src & 0xffffff;
    unsigned rb = 0xff00ff, g = 0xff00;
    return ((((dst&rb)*(256-a)+(src&rb)*a)>>8)&rb) |
           ((((dst&g)*(256-a)+(src&g)*a)>>8)&g);
}

void rect(Box b, unsigned color)
{
    int x1 = max(b.x, 0), x2 = min(width, b.x+b.w);
    for (int y=max(0,b.y); y<min(height,b.y+b.h); y++)
        for (int x=x1; x<x2; x++) canvas[y*width+x] = color;
}

void wallpaper(void)
{
    if (!background && picture) memcpy(canvas, picture, width*height*4);
    else rect((Box){0,0,width,height}, background == 1 ? NAVY : 0x116C75);
}

void roundbox(Box b, int radius, unsigned color, int opacity)
{
    int r = min(radius, min(b.w,b.h)/2);
    for (int j=max(0,-b.y); j<min(height-b.y,b.h); j++) {
        int dy = max(0, r-1-min(j,b.h-1-j)), skip = 0;
        while ((r-skip)*(r-skip) + dy*dy > r*r) skip++;
        int end = min(width,b.x+b.w-skip);
        int off = (b.y+j)*width;
        int begin = max(0,b.x+skip);
        if (opacity==255) {
            for (int i=begin; i<end; i++) canvas[off+i]=color;
        } else {
            for (int i=begin; i<end; i++)
                canvas[off+i] = blend(canvas[off+i], color, opacity);
        }
    }
}

void shadow(Box b)
{
    /* Only shade the exposed border. Blending the full area under an
     * opaque window on every keystroke is expensive on emulated CPUs. */
    for (int j=-10; j<b.h+10; j++) {
        int y=b.y+4+j;
        if (y<0 || y>=height) continue;
        int dy=max(0,max(-j,j-b.h+1));
        for (int i=-10; i<b.w+10; i++) {
            if (dy==0 && j<b.h-4 && i==0) i=b.w;
            int x=b.x+i;
            if (x<0 || x>=width) continue;
            int dx=max(0,max(-i,i-b.w+1));
            int a=clamp(72-(dx*dx+dy*dy)*7/10,0,72);
            unsigned *dst=canvas+y*width+x;
            *dst=blend(*dst,0x07142B,a);
        }
    }
}

void icon(int id, int x, int y, int side)
{
    int offset = side==16 ? 0 : side==24 ? 256 : side==32 ? 832 : 1856;
    const unsigned *src = icons[id]+offset;
    for (int j=0; j<side; j++)
        for (int i=0; i<side; i++) {
            unsigned p = *src++;
            if (!(p>>24) || (unsigned)(y+j)>=(unsigned)height ||
                (unsigned)(x+i)>=(unsigned)width) continue;
            unsigned *dst = canvas+(y+j)*width+x+i;
            *dst = blend(*dst,p,p>>24);
        }
}

int decode(const char **s)
{
    unsigned cp = (unsigned char)*(*s)++;
    if (cp < 128) return cp;
    int n = cp>=0xf0 ? 3 : cp>=0xe0 ? 2 : cp>=0xc2 ? 1 : 0;
    if (!n || cp>0xf4) return '?';
    cp &= 63 >> n;
    while (n--) {
        unsigned next = (unsigned char)**s;
        if ((next&192)!=128) return '?';
        (*s)++;
        cp = (cp<<6) | (next&63);
    }
    return cp < 32 ? '?' : (int)cp;
}

static struct glyph *glyph(int font, int cp)
{
    return &glyphs[font][cp<384 ? cp : '?'];
}

int measure(int font, const char *s)
{
    int w=0;
    while (*s) w += glyph(font,decode(&s))->advance;
    return w;
}

void limited(int x, int y, int font, unsigned color, const char *s, int room)
{
    int end = min(width,x+room);
    while (*s) {
        struct glyph *g = glyph(font,decode(&s));
        if (x+g->advance > end) break;
        for (int j=max(0,-y); j<min(26,height-y); j++)
            for (int i=max(0,-x); i<min(24,end-x); i++) {
                uint8_t a = g->mask[j][i];
                if (!a) continue;
                unsigned *p = canvas+(y+j)*width+x+i;
                *p = blend(*p,color,a);
            }
        x += g->advance;
    }
}

void text(int x, int y, int font, unsigned color, const char *s)
{
    limited(x,y,font,color,s,width-x);
}

void center(Box b, int font, unsigned color, const char *s)
{
    int h = font==LARGE ? 24 : font==SMALL ? 15 : 18;
    int pad = max(0,(b.w-measure(font,s))/2);
    limited(b.x+pad,b.y+(b.h-h)/2,font,color,s,b.w-pad);
}

void mono(int x, int y, int cp, unsigned color)
{
    if (x<0 || x+8>width || y<0 || y+16>height) return;
    const uint8_t *g = spleen_lookup(cp);
    for (int r=0; r<16; r++)
        for (int k=0; k<8; k++)
            if (g[r] & (0x80>>k)) canvas[(y+r)*width+x+k] = color;
}

static void copy_region(int x, int y, int w, int h)
{
    w = min(width-x,w);
    h = min(height-y,h);
    for (int j=0; j<h; j++) {
        unsigned *src = canvas+(y+j)*width+x;
        uint8_t *dst = pixels+(y+j)*stride+x*(depth/8);
        if (depth == 32) memcpy(dst,src,w*4);
        else for (int i=0; i<w; i++) {
            *dst++ = src[i];
            *dst++ = src[i]>>8;
            *dst++ = src[i]>>16;
        }
    }
}

void present(bool all)
{
    static int oldx, oldy;
    static const char *arrow[] = {
        "X","XX","X.X","X..X","X...X","X....X","X.....X","X......X",
        "X.......X","X........X","X.........X","X..........X","X...........X",
        "X......XXXXXXX","X...X..X","X..X X..X","X.X  X..X","XX    X..X",
        "X     X..X","       XX"
    };
    unsigned under[20][14];
    if (!all) copy_region(oldx,oldy,14,20);
    int h = min(20,height-my), w = min(14,width-mx);
    for (int j=0; j<h; j++) {
        unsigned *dst = canvas+(my+j)*width+mx;
        memcpy(under[j],dst,w*4);
        for (int i=0; i<w && arrow[j][i]; i++)
            if (arrow[j][i]!=' ') dst[i] = arrow[j][i]=='X' ? 0x091626 : WHITE;
    }
    if (all) copy_region(0,0,width,height);
    else copy_region(mx,my,14,20);
    for (int j=0; j<h; j++) memcpy(canvas+(my+j)*width+mx,under[j],w*4);
    oldx=mx;
    oldy=my;
}

/* Scale a client's last complete frame while a new configure is pending. */
void blit(Box b, const uint32_t *src, int w, int h)
{
    for (int y=max(0,-b.y); y<min(b.h,height-b.y); y++) {
        const uint32_t *row=src+(y*h/b.h)*w;
        int start=max(0,-b.x), end=min(b.w,width-b.x);
        if (start>=end) continue;
        uint32_t *out=canvas+(y+b.y)*width+b.x+start;
        if (w==b.w) memcpy(out,row+start,(end-start)*sizeof *out);
        else for (int x=start; x<end; x++) *out++=row[x*w/b.w];
    }
}
