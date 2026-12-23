/** Falling clusters, contact delay and single-finger gesture arbitration. */
#include "game.h"
#include <stdlib.h>

uint16_t shape(int type)
{
    // Low nibble first, one bit per cell. The last two are a star and a trio.
    static const uint16_t masks[TYPES]={0x27,0x63,0x36,0x33,0x71,0x74,0xf,0x272,0x13};
    return masks[type];
}

int color(int type)
{
    static const int colors[TYPES]={1,2,5,3,4,5,1,3,2};
    return colors[type];
}

unsigned level(const Game *g) { return 1+g->lines/10; }

static int draw(Game *g)
{
    if (!g->remaining) {
        for (int i=0;i<TYPES;i++) g->bag[i]=i;
        g->remaining=TYPES;
    }
    g->seed=g->seed*1664525u+1013904223u;
    int i=(g->seed>>8)%g->remaining;
    int result=g->bag[i];
    g->bag[i]=g->bag[--g->remaining];
    return result;
}

static bool fits(const Game *g, uint16_t mask, int x, int y)
{
    for (int i=0;i<16;i++) {
        if (!(mask&(1u<<i))) continue;
        int col=x+i%4, row=y+i/4;
        if (col<0 || col>=WIDTH || row<0 || row>=HEIGHT || g->board[row][col]) return false;
    }
    return true;
}

int landing(const Game *g)
{
    int y=g->y;
    while (fits(g,g->mask,g->x,y+1)) y++;
    return y;
}

static void spawn(Game *g)
{
    g->type=g->next;
    g->next=draw(g);
    g->mask=shape(g->type);
    g->x=(g->mask&0x4444 || g->mask&8)?3:4;
    g->y=g->gravity=g->grounded=0;
    g->finger=(Gesture){0};
    if (!fits(g,g->mask,g->x,0)) g->phase=OVER;
    g->dirty=true;
}

void game_init(Game *g, uint32_t seed)
{
    *g=(Game){.seed=seed,.phase=READY};
    g->next=draw(g);
    spawn(g);
}

void game_pause(Game *g)
{
    if (g->phase==PLAY) { g->phase=PAUSED; g->sound=PAUSE; }
    g->finger=(Gesture){0};
    g->dirty=true;
}

void game_key(Game *g)
{
    if (g->phase==PLAY) {
        game_pause(g);
        return;
    }
    if (g->phase==OVER) game_init(g,g->seed);
    g->sound=g->phase==PAUSED ? RESUME : START;
    g->phase=PLAY;
    g->finger=(Gesture){0};
    g->dirty=true;
}

static void settle(Game *g,Sound impact)
{
    for (int i=0;i<16;i++)
        if (g->mask&(1u<<i)) g->board[g->y+i/4][g->x+i%4]=color(g->type);
    int dest=HEIGHT;
    for (int y=HEIGHT-1;y>=0;y--) {
        int x=0;
        while (x<WIDTH && g->board[y][x]) x++;
        if (x==WIDTH) continue;
        dest--;
        for (x=0;x<WIDTH;x++) g->board[dest][x]=g->board[y][x];
    }
    for (int y=0;y<dest;y++)
        for (int x=0;x<WIDTH;x++) g->board[y][x]=0;
    if (dest) {
        g->score+=(100*dest*dest+50*g->chain)*level(g);
        g->chain++;
        g->lines+=dest;
    } else g->chain=0;
    spawn(g);
    g->sound=g->phase==OVER ? FINISH : !dest ? impact : g->chain>1 ? CHAIN : CLEAR;
}

static void shift(Game *g, int dx)
{
    if (!fits(g,g->mask,g->x+dx,g->y)) return;
    g->sound=STEP;
    g->x+=dx;
    g->dirty=true;
}

static void rotate(Game *g)
{
    uint16_t m=0;
    for (int i=0;i<16;i++)
        if (g->mask&(1u<<i)) m|=1u<<(4*(i%4)+3-i/4);
    while (!(m&0x1111)) m>>=1;
    // Clamp to the wall and floor, then allow a one-cell nudge around rubble.
    int base_x=g->x,base_y=g->y;
    for (int i=0;i<16;i++) {
        if (!(m&(1u<<i))) continue;
        if (base_x+i%4>=WIDTH) base_x=WIDTH-1-i%4;
        if (base_y+i/4>=HEIGHT) base_y=HEIGHT-1-i/4;
    }
    const int offsets[]={0,-1,1};
    for (int up=0;up<=1;up++) {
        for (int i=0;i<3;i++) {
            int x=base_x+offsets[i];
            if (!fits(g,m,x,base_y-up)) continue;
            g->sound=TURN;
            g->mask=m;
            g->x=x;
            g->y=base_y-up;
            g->dirty=true;
            return;
        }
    }
}

static bool center(int x) { return x>=108 && x<252; }

void game_tick(Game *g, int ms)
{
    if (g->phase!=PLAY) return;
    if (ms>250) { game_pause(g); return; }
    Gesture *f=&g->finger;
    int fall_ms=ms;
    if (f->held) {
        f->age+=ms;
        if (center(f->x) && !f->moved && !f->fast && f->age>=280) {
            fall_ms=f->age-280;
            g->gravity=0;
            f->fast=true;
        }
    }
    int interval=level(g)>=13 ? 100 : 820-60*(int)level(g);
    if (f->fast) interval=45;
    g->gravity+=fall_ms;
    while (g->gravity>=interval) {
        g->gravity-=interval;
        if (!fits(g,g->mask,g->x,g->y+1)) break;
        g->grounded=0;
        ms=g->gravity;
        g->y++;
        g->dirty=true;
    }
    if (fits(g,g->mask,g->x,g->y+1)) g->grounded=0;
    else if ((g->grounded+=ms)>=350) settle(g,LAND);
}

void game_touch(Game *g, Touch event, int x, int y)
{
    Gesture *f=&g->finger;
    if (event==CANCEL) { *f=(Gesture){0}; return; }
    if (event==DOWN) {
        *f=(Gesture){.held=true,.x=x,.anchor=x,.y=y};
        return;
    }
    if (!f->held) return;
    int dx=x-f->x, dy=y-f->y;
    if (abs(dx)>12 || abs(dy)>12) f->moved=true;
    if (g->phase!=PLAY) {
        if (event==UP) {
            f->held=false;
            if (!f->moved) game_key(g);
        }
        return;
    }
    if (!f->fast && !f->sliding && dy>=56 && dy>abs(dx) && f->age<=320) {
        int bottom=landing(g);
        g->score+=2*(bottom-g->y);
        g->y=bottom;
        settle(g,DROP);
        return;
    }
    if (!f->fast && abs(dx)>=24 && abs(dx)>abs(dy)) f->sliding=true;
    while (f->sliding && abs(x-f->anchor)>=24) {
        int step=x>f->anchor ? 1 : -1;
        shift(g,step);
        f->anchor+=24*step;
    }
    if (event==UP) {
        if (!f->moved && !f->fast) {
            if (center(f->x)) rotate(g);
            else shift(g,f->x<108 ? -1 : 1);
        }
        *f=(Gesture){0};
    }
}
