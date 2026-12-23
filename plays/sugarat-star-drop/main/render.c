/** Opaque pixel art for the round LCD and desktop preview. */
#include "game.h"
#include <stdio.h>
#include <string.h>

enum {
    INK=0x0a0e24, BG=0x17183a, EDGE=0x51568e, WHITE=0xfff6e4,
    MINT=0x65ffdc, GOLD=0xffcc55, PINK=0xff6586, MUTED=0xa0a7e0
};
static uint32_t *frame;

static void box(int x,int y,int w,int h,uint32_t c)
{
    for (int j=y;j<y+h;j++)
        for (int i=x;i<x+w;i++) frame[j*SIDE+i]=c;
}

static void label(int cx,int y,const char *text,int c,int k)
{
    static const char font[][6]={
        "75557","26227","71747","71717","55711","74717","74757","71111","75757","75717",
        "25755","65656","74447","65556","74647","74644","74557","55755","72227","11152",
        "55655","44447","57755","57555","75557","75644","75571","75655","74317","72222",
        "55557","55552","55775","55255","55222","71247"
    };
    int x=cx-(int)strlen(text)*2*k;
    for (;*text;text++,x+=4*k) {
        if (*text==' ') continue;
        int id=*text<='9'?*text-'0':10+*text-'A';
        for (int j=0;j<5;j++)
            for (int i=0;i<3;i++)
                if ((font[id][j]-'0')&(4>>i)) box(x+i*k,y+j*k,k,k,c);
    }
}

static void number(int x,int y,unsigned n,int c)
{
    char text[12];
    snprintf(text,sizeof text,"%02u",n);
    label(x,y,text,c,n<10000 ? 2:1);
}

static void tile(int x,int y,int key)
{
    static const int light[]={0,MINT,PINK,GOLD,0x599fff,0xbd87ff};
    static const int dark[]={0,0x178f96,0xbd3768,0xd67a37,0x354cc0,0x7842cc};
    box(x+1,y,5,7,dark[key]);
    box(x,y+1,7,5,dark[key]);
    box(x+1,y,5,5,light[key]);
    box(x,y+1,6,5,light[key]);
    box(x+1,y+1,2,1,WHITE);
    box(x+1,y+2,1,1,WHITE);
}

static void sky(void)
{
    static const int stars[][3]={
        {37,29,GOLD},{145,32,MINT},{25,130,EDGE},{155,130,GOLD},
        {56,161,EDGE},{115,15,EDGE},{122,159,MINT},{20,60,EDGE}
    };
    static const int dots[][2]={{30,43},{17,51},{42,137},{157,49},{165,108},
        {150,143},{75,166},{100,171},{65,14},{34,139},{131,25}};
    for (int y=0;y<SIDE;y++) {
        for (int x=0;x<SIDE;x++) {
            int dx=2*x-179,dy=2*y-179,r=dx*dx+dy*dy;
            frame[y*SIDE+x]=r>180*180?0:r>172*172 && r<=174*174?0x282b56:BG;
        }
    }
    for (int i=0;i<8;i++) {
        box(stars[i][0]-2,stars[i][1],5,1,stars[i][2]);
        box(stars[i][0],stars[i][1]-2,1,5,stars[i][2]);
    }
    for (int i=0;i<11;i++) box(dots[i][0],dots[i][1],2,2,EDGE);
    box(47,25,86,130,EDGE);
    box(48,24,84,132,EDGE);
    box(48,25,84,130,INK);
    for (int x=50;x<=130;x+=8)
        for (int y=26;y<=154;y+=8) box(x,y,1,1,0x1c2342);
    for (int i=0;i<2;i++) {
        for (int j=0;j<2;j++) {
            box(48+i*80,24+j*131,4,1,MINT);
            box(47+i*85,25+j*125,1,4,MINT);
        }
    }
}

void render(const Game *g,uint32_t pixels[SIDE*SIDE])
{
    frame=pixels;
    sky();
    label(26,67,"SCORE",MUTED,1);
    number(26,79,g->score,WHITE);
    label(26,102,"LINES",MUTED,1);
    number(26,111,g->lines,MINT);
    label(154,67,"NEXT",MUTED,1);
    label(154,102,"LV",MUTED,1);
    number(154,111,level(g),GOLD);
    uint16_t next=shape(g->next);
    int w=next&8?4:next&0x4444?3:2;
    int h=next>255?3:next>15?2:1;
    for (int i=0;i<16;i++)
        if (next&(1u<<i)) tile(154-4*w+i%4*8,85-4*h+i/4*8,color(g->next));
    for (int y=0;y<HEIGHT;y++)
        for (int x=0;x<WIDTH;x++)
            if (g->board[y][x]) tile(50+8*x,26+8*y,g->board[y][x]);
    if (g->phase!=OVER) {
        int bottom=landing(g);
        for (int i=0;i<16;i++) {
            if (!(g->mask&(1u<<i))) continue;
            int x=50+(g->x+i%4)*8,y=26+(bottom+i/4)*8;
            box(x,y,7,7,0x388593);
            box(x+1,y+1,5,5,0x133548);
        }
        if (bottom-g->y>=6) {
            int col=(g->mask&0x2222)?1:0;
            for (int i=0;i<3;i++) {
                int x=52+8*(g->x+col),y=54+8*g->y+i*6;
                box(x,y,3,1,0x388593);
                box(x+1,y+1,1,1,MINT);
            }
        }
        for (int i=0;i<16;i++)
            if (g->mask&(1u<<i)) tile(50+(g->x+i%4)*8,26+(g->y+i/4)*8,color(g->type));
    }
    if (g->chain>=2) {
        char bonus[12];
        snprintf(bonus,sizeof bonus,"CHAIN %d",g->chain%100);
        label(90,159,bonus,GOLD,1);
    }
    if (g->phase!=PLAY) {
        static const char *titles[]={"STAR DROP","","PAUSED","GAME OVER","EXIT FAIL","EXIT"};
        static const char *actions[]={"TAP TO PLAY","","TAP TO RESUME","TAP TO RETRY","TAP TO RETURN","RELEASE KEY"};
        box(51,72,78,36,EDGE);
        box(52,73,76,34,BG);
        label(90,79,titles[g->phase],g->phase==OVER?PINK:GOLD,2);
        label(90,96,actions[g->phase],MINT,1);
    }
}
