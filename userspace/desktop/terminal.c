/* SPDX-License-Identifier: EUPL-1.2 */
/* A line terminal for the live /bin/sh. The desktop alone owns the console. */
#include "ui.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

static pid_t child=-1;
static int input=-1, output=-1, used, length, scroll;
static char history[16384], command[512], previous[512];

static void append(const char *s, int n)
{
    if (used+n>=(int)sizeof history) {
        int skip=used/2;
        while (skip<used && history[skip++]!='\n') {}
        memmove(history,history+skip,used-skip);
        used-=skip;
    }
    memcpy(history+used,s,n);
    used+=n;
    history[used]=0;
    scroll=0;
    dirty=true;
}

void term_start(void)
{
    int in[2], out[2];
    used=length=scroll=0;
    command[0]=history[0]=previous[0]=0;
    if (pipe(in)) goto failed;
    if (pipe(out)) { close(in[0]); close(in[1]); goto failed; }
    child=fork();
    if (!child) {
        dup2(in[0],0);
        dup2(out[1],1);
        dup2(out[1],2);
        close(in[0]); close(in[1]); close(out[0]); close(out[1]);
        signal(SIGPIPE,SIG_DFL);
        if (chdir("/")) _exit(127);
        execl("/bin/sh","sh","--desktop",(char *)NULL);
        _exit(127);
    }
    close(in[0]); close(out[1]);
    if (child<0) { close(in[1]); close(out[0]); goto failed; }
    input=in[1]; output=out[0];
    fcntl(input,F_SETFL,O_NONBLOCK);
    return;
failed:
    toast("Kabuk başlatılamadı");
}

void term_stop(void)
{
    if (input>=0) close(input);
    if (output>=0) close(output);
    if (child>0) {
        if (waitpid(child,NULL,WNOHANG)==0) {
            kill(child,SIGTERM);
            while (waitpid(child,NULL,0)<0 && errno==EINTR) {}
        }
    }
    input=output=-1;
    child=-1;
}

int term_fd(void) { return output; }

void term_read(void)
{
    char buf[1024];
    int n=read(output,buf,sizeof buf);
    if (n>0) append(buf,n);
    else if (!n || (errno!=EAGAIN && errno!=EINTR)) {
        term_stop();
        toast("Kabuk kapandı. Enter ile yeniden açın.");
    }
}

void term_command(const char *s)
{
    if (input<0) term_start();
    if (input<0) return;
    char buf[sizeof command+1];
    int n=snprintf(buf,sizeof buf,"%s\n",s);
    if (n<=0 || n>=(int)sizeof buf || write(input,buf,n)!=n) {
        toast("Komut iletilemedi");
        return;
    }
    if (*s) snprintf(previous,sizeof previous,"%s",s);
    length=0;
    command[0]=0;
}

void term_key(int code)
{
    if (code==PGUP) { scroll+=5; return; }
    if (code==PGDOWN) { scroll=max(0,scroll-5); return; }
    scroll=0;
    if (code=='\n') {
        if (input<0) term_start();
        else term_command(command);
        return;
    }
    if (code==UP) length=snprintf(command,sizeof command,"%s",previous);
    if (code==DOWN) length=0;
    if (code=='\b' && length) {
        do length--; while (length && (command[length]&0xc0)==0x80);
    } else if (code>=32 && code<=255 && length<(int)sizeof command-1)
        command[length++]=code;
    command[length]=0;
}

void term_draw(Box b)
{
    rect(b,NAVY);
    int cols=(b.w-28)/8, rows=(b.h-24)/18;
    char lines[sizeof history+sizeof command];
    memcpy(lines,history,used);
    memcpy(lines+used,command,length+1);
    /* Reflow the scrollback at the current window width. */
    int first=0;
    for (int pass=0; pass<2; pass++) {
        const char *s=lines;
        int x=0, y=0;
        while (*s) {
            int cp=decode(&s);
            if (cp=='\r') continue;
            if (cp=='\n') { x=0; y++; continue; }
            if (pass && y>=first && y<first+rows)
                mono(b.x+14+x*8,b.y+13+(y-first)*18,cp,y==0?MINT:0xE1EEFF);
            if (++x==cols) { x=0; y++; }
        }
        if (!pass) {
            scroll=min(scroll,max(0,y-rows+1));
            first=max(0,y-rows+1-scroll);
        } else if (!scroll && input>=0)
            rect((Box){b.x+14+x*8,b.y+13+(y-first)*18,2,16},MINT);
    }
}
