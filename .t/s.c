#include "../menu.h"
#include "../ui_text.h"
#include <stdio.h>
static void cap(SDL_Renderer *r,const char *f){ SDL_Surface *s=SDL_RenderReadPixels(r,NULL); SDL_SaveBMP(s,f); SDL_DestroySurface(s); SDL_RenderPresent(r); }
int main(void){ SDL_Init(SDL_INIT_VIDEO); static render_game_t rg; if(!rg_create(&rg,"t",1200,800,5)) return 1; ui_text_init(rg.renderer);
  static finale_t f; finale_init(&f,rg.renderer); finale_start(&f); f.stage=FINALE_BLACK; f.t=0;
  float dt=1.0f/60; int shots=0;
  for(int i=0;i<60*12;i++){ finale_update(&f,&rg,dt);
    if(f.shout_time>=0.5f && shots==0){ finale_draw(&f,&rg); cap(rg.renderer,".t/shout1.bmp"); shots++; printf("shout at stage %d lily y %.0f\n",f.stage,f.actors[ACTOR_LILY].pos.y); }
    if(f.shout_time>=1.6f && shots==1){ finale_draw(&f,&rg); cap(rg.renderer,".t/shout2.bmp"); shots++; printf("stage %d\n",f.stage); }
    if(f.shout_time>=2.5f && shots==2){ printf("after: shout hidden=%d stage %d\n",f.shout_time>=2.2f,f.stage); shots++; } }
  finale_quit(&f); ui_text_quit(); rg_destroy(&rg); SDL_Quit(); }
