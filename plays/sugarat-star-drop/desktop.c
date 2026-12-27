/** SDL2 preview. Mouse drags share the badge recognizer. Space emulates the key. */
#include <SDL.h>
#include "game.h"

int main(void)
{
    if (SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO)<0) goto fail;
    SDL_Window *window=SDL_CreateWindow("Sugarat Star Drop",SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,540,540,SDL_WINDOW_ALLOW_HIGHDPI);
    if (!window) goto fail;
    SDL_Renderer *renderer=SDL_CreateRenderer(window,-1,0);
    if (!renderer || SDL_RenderSetLogicalSize(renderer,360,360)<0) goto fail;
    SDL_Texture *texture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGB888,
        SDL_TEXTUREACCESS_STREAMING,SIDE,SIDE);
    if (!texture) goto fail;
    static uint32_t pixels[SIDE*SIDE];
    SDL_AudioSpec want={.freq=RATE,.format=AUDIO_S16SYS,.channels=1,.samples=256};
    SDL_AudioDeviceID device=SDL_OpenAudioDevice(NULL,0,&want,NULL,0);
    if (!device) SDL_Log("Silent preview: %s",SDL_GetError());
    else SDL_PauseAudioDevice(device,0);
    Game game;
    game_init(&game,SDL_GetPerformanceCounter());
    Uint32 previous=SDL_GetTicks(),press=0;
    bool running=true,held=false;
    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            switch (e.type) {
                case SDL_QUIT: running=false; break;
                case SDL_WINDOWEVENT:
                    if (e.window.event==SDL_WINDOWEVENT_FOCUS_LOST) {
                        game_pause(&game);
                        held=false;
                    }
                    game.dirty=true;
                    break;
                case SDL_MOUSEBUTTONDOWN: {
                    int dx=e.button.x-180,dy=e.button.y-180;
                    if (e.button.button==SDL_BUTTON_LEFT && dx*dx+dy*dy<=180*180 &&
                        e.button.y>=50 && e.button.y<310)
                        game_touch(&game,DOWN,e.button.x,e.button.y);
                    break;
                }
                case SDL_MOUSEBUTTONUP:
                    if (e.button.button==SDL_BUTTON_LEFT)
                        game_touch(&game,UP,e.button.x,e.button.y);
                    break;
                case SDL_MOUSEMOTION:
                    game_touch(&game,MOVE,e.motion.x,e.motion.y);
                    break;
                case SDL_KEYDOWN:
                    if (e.key.keysym.sym==SDLK_ESCAPE) running=false;
                    if (!e.key.repeat && e.key.keysym.sym==SDLK_SPACE) {
                        press=SDL_GetTicks();
                        held=true;
                    }
                    break;
                case SDL_KEYUP:
                    if (held && e.key.keysym.sym==SDLK_SPACE) {
                        if (SDL_GetTicks()-press>=1200) running=false;
                        else game_key(&game);
                        held=false;
                    }
                    break;
            }
        }
        Uint32 now=SDL_GetTicks();
        game_tick(&game,now-previous);
        previous=now;
        if (device && game.sound) {
            Voice voice={game.sound,0};
            int16_t samples[BLOCK];
            SDL_ClearQueuedAudio(device);
            while (voice.effect) {
                synth(&voice,samples,65);
                if (SDL_QueueAudio(device,samples,sizeof samples)<0) goto fail;
            }
        }
        game.sound=QUIET;
        if (game.dirty) {
            render(&game,pixels);
            if (SDL_UpdateTexture(texture,NULL,pixels,SIDE*sizeof(*pixels))<0 ||
                SDL_RenderClear(renderer)<0 || SDL_RenderCopy(renderer,texture,NULL,NULL)<0) goto fail;
            SDL_RenderPresent(renderer);
            game.dirty=false;
        }
        if (SDL_getenv("STAR_DROP_SMOKE")) running=false;
        SDL_Delay(8);
    }
    if (device) SDL_CloseAudioDevice(device);
    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
fail:
    SDL_Log("Star Drop: %s",SDL_GetError());
    SDL_Quit();
    return 1;
}
