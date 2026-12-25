#pragma once
#include <stdbool.h>
#include <stdint.h>

/* The play owns its state, layout, controls, timing and rules. */
enum { WIDTH=320, HEIGHT=240 };
enum {
    KEY_A=1, KEY_B=2, KEY_UP=4, KEY_DOWN=8,
    KEY_LEFT=16, KEY_RIGHT=32, KEY_MENU=64, KEY_HOME=128
};
#define RGB(r,g,b) ((uint16_t)((((r)&248)<<8)|(((g)&252)<<3)|((b)>>3)))
void play_init(void);
void play_tick(uint32_t ms, unsigned held, unsigned pressed);

void rect(int x, int y, int w, int h, uint16_t color);
void text(int x, int y, const char *utf8, uint16_t fg, uint16_t bg);
void tone(unsigned hz);
void click_sound(void);
void present(int x, int y, int w, int h);

/* Compact, resolution-independent drawing commands for the preview host. */
void pill(int x,int y,int w,int h,int radius,uint16_t color);
void disc(int x,int y,int radius,uint16_t color);
void stroke(int x,int y,int x2,int y2,int thickness,uint16_t color);
