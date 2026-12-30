/* SPDX-License-Identifier: EUPL-1.2 */
/* Standalone Linux ELF. Uses standard Wayland client APIs, no REaOS syscalls. */
#define _GNU_SOURCE
#include <gnu/libc-version.h>
#include <linux/input-event-codes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/utsname.h>
#include <unistd.h>
#include "window.h"

const char app_title[]="Piksel Atölyesi";
static char identity[128];

enum { COLS=32, ROWS=18, COLORS=10 };
static const unsigned palette[COLORS]={
    0x182443,0x3F457E,0x736ACA,0xFFA08B,0xFFCF83,
    0xFFF3CC,0x327AA4,0x26B7B2,0x74EDC5,0xFFFFFF
};
static uint8_t grid[ROWS][COLS],previous[ROWS][COLS];
static struct glyph { uint8_t advance, mask[26][24]; } fonts[4][384];
static int cell,left,top,pen=8,px,py,lx=-1,ly;
static bool drawing,lines=true,undo;

static void landscape(void)
{
    for (int y=0; y<ROWS; y++) for (int x=0; x<COLS; x++) {
        int dx=x-21,dy=y-7;
        int c=y<3 ? 1 : y<5 ? 2 : y<9 ? 3 : y<11 ? 4 : y<14 ? 6 : 1;
        if (dx*dx+dy*dy<=12) c=5;
        if (y>10 && abs(dx)<4 && (x*7+y*11)%5<2) c=4;
        if (y>10 && (x*7+y*5)%17==0) c=7;
        if (y<5 && (x*3+y*7)%31==3) c=5;
        if ((y>5+abs(x-8)*2/3 || y>7+abs(x-15)) && y<=10) c=1;
        if (y>6+abs(x-2) || y>7+abs(x-30) || y>14+x/5 || y>15+(31-x)/4) c=0;
        if (y==15 && (x==4 || x==5)) c=8;
        grid[y][x]=c;
    }
}

static void block(int x,int y,int width,int height,unsigned color)
{
    if (x<0 || y<0 || x+width>view_width || y+height>view_height) return;
    for (int j=y; j<y+height; j++) for (int i=x; i<x+width; i++) pixels[j*view_width+i]=color;
}

static void label(int x,int y,int font,unsigned color,const char *s)
{
    while (*s) {
        int ch=(unsigned char)*s++;
        if (ch>=192 && *s) ch=(ch&31)*64+(*s++&63);
        const struct glyph *g=&fonts[font][ch<384?ch:63];
        for (int j=0; j<26 && y+j<view_height; j++) for (int i=0; i<24 && x+i<view_width; i++) {
            unsigned a=g->mask[j][i];
            if (!a) continue;
            uint32_t *p=pixels+(j+y)*view_width+i+x;
            unsigned rb=0xff00ff,gr=0xff00;
            *p=((((color&rb)*a+(*p&rb)*(256-a))>>8)&rb) |
               ((((color&gr)*a+(*p&gr)*(256-a))>>8)&gr);
        }
        x+=g->advance;
    }
}

void app_paint(void)
{
    block(0,0,view_width,view_height,0x131C32);
    block(0,0,view_width,58,0x202C47);
    for (int i=0; i<COLORS; i++) {
        int x=16+i*27;
        if (i==pen) block(x-3,15,26,28,0xFFFFFF);
        block(x,18,20,22,palette[i]);
    }
    const char *tools[]={"Izgara","Geri al","Temizle"};
    for (int i=0; i<3; i++) {
        int x=view_width-226+i*72;
        block(x,13,66,32,!i&&lines ? 0x346C90 : 0x354463);
        label(x+9,21,0,i==1&&!undo ? 0x96A8C3 : 0xFFFFFF,tools[i]);
    }
    cell=(view_width-36)/COLS;
    if ((view_height-112)/ROWS<cell) cell=(view_height-112)/ROWS;
    left=(view_width-COLS*cell)/2;
    top=58+(view_height-94-ROWS*cell)/2;
    block(left-2,top-2,COLS*cell+4,ROWS*cell+4,0x445674);
    for (int y=0; y<ROWS; y++) for (int x=0; x<COLS; x++)
        block(left+x*cell,top+y*cell,cell-lines,cell-lines,palette[grid[y][x]]);
    block(0,view_height-36,view_width,36,0x202C47);
    label(16,view_height-26,0,0x8EF3D3,identity);
    label(view_width-117,view_height-26,0,0xDBE8FF,"32 × 18 piksel");
}

static void stroke(void)
{
    if (px<left || py<top || px>=left+COLS*cell || py>=top+ROWS*cell) { lx=-1; return; }
    int x=(px-left)/cell,y=(py-top)/cell;
    if (lx<0) { lx=x; ly=y; }
    int n=abs(x-lx)+abs(y-ly)+1;
    for (int i=0; i<=n; i++) grid[ly+(y-ly)*i/n][lx+(x-lx)*i/n]=pen;
    lx=x; ly=y;
    redraw=true;
}

void app_move(int x,int y)
{
    px=x; py=y;
    if (drawing) stroke();
}

static void tool(int index)
{
    switch (index) {
    case 0: lines=!lines; break;
    case 1: if (undo) { memcpy(grid,previous,sizeof grid); undo=false; } break;
    case 2: memcpy(previous,grid,sizeof grid); undo=true; memset(grid,9,sizeof grid); break;
    }
}

void app_button(bool state)
{
    drawing=false;
    if (!state) return;
    redraw=true;
    if (py>=13 && py<45 && px>=view_width-226 && px<view_width-10) {
        tool((px-view_width+226)/72);
    } else if (py>=13 && py<45 && px>=13 && px<13+27*COLORS) pen=(px-13)/27;
    else if (px>=left && px<left+COLS*cell && py>=top && py<top+ROWS*cell) {
        memcpy(previous,grid,sizeof grid);
        undo=drawing=true;
        lx=-1;
        stroke();
    }
}

void app_key(unsigned code)
{
    if (code>=KEY_1 && code<=KEY_0) pen=code-KEY_1;
    if (code==KEY_G) tool(0);
    if (code==KEY_Z) tool(1);
    if (code==KEY_C) tool(2);
    redraw=true;
}

int app_start(void)
{
    struct utsname info;
    if (uname(&info)) return 1;
    snprintf(identity,sizeof identity,"%.16s   /   glibc %.16s   /   Wayland   /   PID %d",info.sysname,gnu_get_libc_version(),getpid());
    fprintf(stderr,"pixels: %s uid=%d\n",identity,getuid());
    FILE *file=fopen("/usr/share/reaos/type.raw","rb");
    if (!file || fread(fonts,sizeof fonts,1,file)!=1) return 1;
    fclose(file);
    landscape();
    return 0;
}

void app_exit(void) {}
