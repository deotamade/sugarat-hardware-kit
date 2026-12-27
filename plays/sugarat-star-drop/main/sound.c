/** Triangle wave with a short attack and decaying envelope for each note. */
#include "sound.h"
#include <stdlib.h>

typedef struct { int ms, gain, hz[6]; } Cue;
static const Cue cues[]={
    [STEP]={30,3600,{740}},
    [TURN]={40,5400,{659,988}},
    [LAND]={80,7200,{262}},
    [DROP]={50,8200,{392,196}},
    [START]={70,6200,{523,659,784,1047}},
    [PAUSE]={60,4800,{784,523}},
    [RESUME]={60,4800,{523,784}},
    [CLEAR]={60,6900,{659,784,988,1319}},
    [CHAIN]={50,7200,{784,988,1175,1568,1976}},
    [FINISH]={110,6500,{659,523,392,330,262}}
};

void synth(Voice *v,int16_t pcm[BLOCK],int volume)
{
    const Cue *cue=&cues[v->effect];
    int length=cue->ms*(RATE/1000);
    for (int i=0;i<BLOCK;i++) {
        if (!v->effect) { pcm[i]=0; continue; }
        int note=v->offset/length;
        int pos=v->offset%length;
        int phase=pos*cue->hz[note]%RATE;
        int wave=RATE/4-abs(phase-RATE/2);
        int amp=cue->gain*volume/100;
        amp=pos<48 ? amp*pos/48 : amp*(length-pos)/(length-48);
        pcm[i]=wave*amp/(RATE/4);
        v->offset++;
        if (pos+1==length && !cue->hz[note+1]) *v=(Voice){0};
    }
}
