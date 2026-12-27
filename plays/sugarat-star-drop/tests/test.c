/** Keyless host checks and deterministic 360 px renders. */
#include "game.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void tap(Game *g,int x)
{
    game_touch(g,DOWN,x,150);
    game_touch(g,UP,x,150);
}

static void drop(Game *g)
{
    game_touch(g,DOWN,175,100);
    game_touch(g,UP,178,210);
}

static void snapshot(Game *g,const char *path)
{
    static uint32_t frame[SIDE*SIDE];
    render(g,frame);
    FILE *out=fopen(path,"wb");
    assert(out);
    fprintf(out,"P6\n360 360\n255\n");
    for (int y=0;y<360;y++) for (int x=0;x<360;x++) {
        uint32_t rgb=frame[(y/2)*SIDE+x/2];
        fputc(rgb>>16,out);
        fputc(rgb>>8,out);
        fputc(rgb,out);
    }
    assert(fclose(out)==0);
}

static void gestures(Game *g)
{
    game_init(g,42);
    assert(g->phase==READY);
    snapshot(g,"ready.ppm");
    tap(g,180);
    assert(g->phase==PLAY && g->sound==START);
    int x=g->x;
    tap(g,107);
    assert(g->x==x-1 && g->sound==STEP);
    tap(g,252);
    assert(g->x==x);
    g->mask=shape(0);
    tap(g,108);
    assert(g->mask==0x232 && g->sound==TURN);
    tap(g,251);
    tap(g,180);
    tap(g,180);
    assert(g->mask==shape(0));
    game_touch(g,DOWN,120,150);
    game_touch(g,MOVE,200,151);
    assert(g->x==x+3);
    game_touch(g,UP,120,150);
    assert(g->x==x && g->mask==shape(0));
    game_touch(g,DOWN,180,150);
    game_tick(g,200);
    game_tick(g,130);
    assert(g->finger.fast && g->y>0);
    game_touch(g,UP,180,150);
    assert(!g->finger.fast && g->mask==shape(0));
    int y=g->y;
    game_tick(g,180);
    assert(g->y==y);
    game_touch(g,DOWN,180,150);
    game_key(g);
    game_tick(g,120);
    game_touch(g,UP,180,150);
    assert(g->phase==PAUSED && g->y==y && g->sound==PAUSE);
    game_key(g);
    assert(g->sound==RESUME);
    game_tick(g,251);
    assert(g->phase==PAUSED);
    tap(g,180);
    g->mask=0x1111;
    g->x=9;
    tap(g,180);
    assert(g->mask==15 && g->x==6);
    g->y=15;
    tap(g,180);
    assert(g->mask==0x1111 && g->y==12);
    int next=g->next;
    game_touch(g,DOWN,170,100);
    game_touch(g,MOVE,176,200);
    game_touch(g,UP,176,200);
    assert(g->sound==DROP && g->type==next && !g->finger.held && g->y==0);
}

static void scoring(Game *g)
{
    game_init(g,13);
    game_key(g);
    g->lines=9;
    for (int n=0;n<2;n++) {
        for (int y=14;y<16;y++) memset(g->board[y],1,8);
        g->type=3;
        g->mask=shape(3);
        g->x=8;
        g->y=14;
        game_tick(g,200);
        assert(g->grounded==200);
        game_tick(g,150);
        assert(g->sound==(n?CHAIN:CLEAR));
        assert(g->chain==n+1 && g->board[15][0]==0);
    }
    assert(g->score==1300 && level(g)==2 && g->lines==13);
    for (int i=0;i<100 && g->phase==PLAY;i++) drop(g);
    assert(g->phase==OVER && g->sound==FINISH);
    tap(g,180);
    assert(g->phase==PLAY && !g->score && !g->lines);
}

static void sample(Game *g)
{
    game_init(g,11);
    game_key(g);
    const char *rows[]={"0000000044","3300000044","3350002241","5550022441",
                       "1113044331","1233044331","2255055444"};
    for (int i=0;i<7;i++)
        for (int j=0;j<10;j++) g->board[9+i][j]=rows[i][j]-'0';
    g->score=1280;
    g->lines=24;
    g->type=0;
    g->mask=shape(0);
    g->next=1;
    g->x=3;
    g->y=4;
    assert(landing(g)==11);
    snapshot(g,"play.ppm");
    drop(g);
    assert(g->lines==25);
}

int main(void)
{
    Game g;
    FILE *out=fopen("sounds.pcm","wb");
    assert(out);
    for (Sound cue=STEP;cue<=FINISH;cue++) {
        Voice v={cue,0},mute=v;
        int peak=0;
        for (int b=0;b<75;b++) {
            int16_t pcm[BLOCK],silent[BLOCK];
            synth(&v,pcm,100);
            synth(&mute,silent,0);
            for (int i=0;i<BLOCK;i++) {
                assert(silent[i]==0);
                if (abs(pcm[i])>peak) peak=abs(pcm[i]);
            }
            assert(fwrite(pcm,sizeof(*pcm),BLOCK,out)==BLOCK);
        }
        assert(peak>1000 && peak<=8200 && !v.effect && !mute.effect);
    }
    assert(fclose(out)==0);
    game_init(&g,9);
    game_key(&g);
    g.y=landing(&g);
    game_tick(&g,200);
    game_tick(&g,150);
    assert(g.sound==LAND);
    gestures(&g);
    scoring(&g);
    sample(&g);
    static uint32_t pixels[SIDE*SIDE];
    for (unsigned i=0;i<3000;i++) {
        if (g.phase==OVER) game_key(&g);
        for (int j=0;j<rand()%10;j++) tap(&g,i%2?80:280);
        for (int j=0;j<rand()%5;j++) tap(&g,180);
        game_tick(&g,rand()%250);
        render(&g,pixels);
        drop(&g);
    }
    puts("Star Drop checks passed");
}
