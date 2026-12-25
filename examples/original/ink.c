#include "play.h"
static int x,y,pen;
static void tile(void){
    rect(x,y,6,6,pen?RGB(255,194,74):RGB(32,216,202));
    present(x,y,6,6);
}
void play_init(void){
    x=160; y=120; pen=0;
    rect(0,0,320,240,RGB(11,17,33));
    text(12,10,"INK   A COLOR   B CLEAR",65535,0);
    tile();
}
void play_tick(uint32_t ms,unsigned held,unsigned pressed){
    (void)ms; (void)held;
    if(!pressed)return;
    if(pressed&KEY_B){play_init();present(0,0,320,240);return;}
    if(pressed&KEY_A)pen=!pen;
    if((pressed&KEY_LEFT)&&x>=8)x-=6;
    if((pressed&KEY_RIGHT)&&x<=308)x+=6;
    if((pressed&KEY_UP)&&y>=38)y-=6;
    if((pressed&KEY_DOWN)&&y<=228)y+=6;
    tile();
}
