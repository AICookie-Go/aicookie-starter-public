#include "play.h"
#include <stdio.h>

// One line per draw operation. A dot terminates the response to a tick.
void rect(int x,int y,int w,int h,uint16_t color) {
    if (w>0 && h>0) printf("r %d %d %d %d %u\n",x,y,w,h,(unsigned)color);
}
void text(int x,int y,const char *s,uint16_t fg,uint16_t bg) {
    if (!s || x<0 || y<0 || x>=WIDTH || y>=HEIGHT) return;
    printf("t %d %d %u %u ",x,y,(unsigned)fg,(unsigned)bg);
    for (int i=0;i<27 && s[i];i++) putchar(s[i]>=32 && s[i]<=126?s[i]:'?');
    putchar('\n');
}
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
