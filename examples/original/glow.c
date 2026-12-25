#include "play.h"
static unsigned lamps, pos, moves;
static unsigned cross(unsigned p){
    unsigned b=1u<<p;
    return (b|(b<<3)|(b>>3)|(p%3?b>>1:0)|(p%3<2?b<<1:0))&511;
}
static void draw(void){
    uint16_t bg=RGB(12,15,36),mint=RGB(101,252,199),white=65535;
    rect(0,0,320,240,bg);
    text(16,15,"GLOW GRID",mint,bg);
    text(192,15,lamps==511?"YOU WIN!":"LIGHT ALL",white,bg);
    for(unsigned i=0;i<9;i++){
        int x=81+54*(i%3),y=43+54*(i/3);
        bool on=lamps&(1<<i);
        rect(x,y,50,50,i==pos?RGB(255,193,78):bg);
        rect(x+2,y+2,46,46,bg);
        rect(x+5,y+5,40,40,on?RGB(26,152,144):RGB(45,52,84));
        rect(x+8,y+8,34,34,on?mint:RGB(34,39,69));
        rect(x+21,y+21,8,8,on?white:RGB(85,94,130));
    }
    char n[]="00";
    n[0]+=moves/10%10;n[1]+=moves%10;
    text(16,214,"A FLIP  B RESET  MOVES",white,bg);
    text(286,214,n,mint,bg);
    present(0,0,320,240);
}
void play_init(void){
    lamps=511^cross(0)^cross(4)^cross(8); pos=4;moves=0;draw();
}
void play_tick(uint32_t ms,unsigned held,unsigned k){
    (void)ms;(void)held;
    if(!k)return;
    if(k&KEY_B){play_init();return;}
    if(lamps==511)return;
    if(k&KEY_LEFT && pos%3)pos--;
    if(k&KEY_RIGHT && pos%3<2)pos++;
    if(k&KEY_UP && pos>=3)pos-=3;
    if(k&KEY_DOWN && pos<6)pos+=3;
    if(k&KEY_A){lamps^=cross(pos);moves++;tone(lamps==511?880:440);}
    draw();
}
