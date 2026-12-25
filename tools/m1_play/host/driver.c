#include "play.h"
#include <stdio.h>

// One line per draw operation. A dot terminates the response to a tick.
void rect(int x,int y,int w,int h,uint16_t color) {
    if (w>0 && h>0) printf("r %d %d %d %d %u\n",x,y,w,h,(unsigned)color);
}
void text(int x,int y,const char *s,uint16_t fg,uint16_t bg) {
    if (!s || x<0 || y<0 || x>=WIDTH || y>=HEIGHT) return;
    printf("t %d %d %u %u ",x,y,(unsigned)fg,(unsigned)bg);
    const unsigned char *u = (const unsigned char *)s;
    for (int i=0; i<108 && u[i]; ++i)
        putchar(u[i]>=32 && u[i]!=127 ? u[i] : '?');
    putchar('\n');
}
void click_sound(void) { puts("k"); }
void tone(unsigned hz) {
    if (hz>=40 && hz<=8000) printf("a %u\n",hz);
}
void present(int x,int y,int w,int h) {
    if(x>=0 && y>=0 && w>0 && h>0 && w<=WIDTH-x && h<=HEIGHT-y)
        printf("p %d %d %d %d\n",x,y,w,h);
}
int main(void) {
    unsigned ms,held,pressed,reset;
    while(scanf("%u%u%u%u",&ms,&held,&pressed,&reset)==4) {
        if(reset) {
            rect(0,0,WIDTH,HEIGHT,0);
            play_init();
            present(0,0,WIDTH,HEIGHT);
        }
        play_tick(ms,held,pressed);
        puts(".");
        fflush(stdout);
    }
    return 0;
}

void pill(int x,int y,int w,int h,int radius,uint16_t color) {
    if(w>0 && h>0 && radius>=0)
        printf("b %d %d %d %d %d %u\n",x,y,w,h,radius,(unsigned)color);
}
void disc(int x,int y,int radius,uint16_t color) {
    if(radius>0) printf("d %d %d %d %u\n",x,y,radius,(unsigned)color);
}
void stroke(int x,int y,int x2,int y2,int thickness,uint16_t color) {
    if(thickness>0) printf("l %d %d %d %d %d %u\n",x,y,x2,y2,thickness,(unsigned)color);
}
