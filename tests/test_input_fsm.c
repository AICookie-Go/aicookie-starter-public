/*
 * test_input_fsm.c — 纯 PC 可运行的 FSM 自测
 *
 *   cc -std=c11 -I../include -I../src test_input_fsm.c ../src/input_fsm.c -o /tmp/test_fsm
 *   /tmp/test_fsm
 *
 * 不依赖 ESP-IDF / Unity，编译完直接跑，用虚构时间覆盖所有分支。
 */
#include "input_fsm.h"

#include <stdio.h>
#include <string.h>

static struct {
    input_event_data_t evts[128];
    int n;
    int failures;
} rec;

static void cb(const input_event_data_t *e, void *ctx)
{
    (void)ctx;
    if (rec.n < 128) {
        rec.evts[rec.n++] = *e;
    }
}

static void reset(void)
{
    /* failures 跨用例累计，不能被 reset 清掉 */
    memset(rec.evts, 0, sizeof(rec.evts));
    rec.n = 0;
}

static int count(input_event_t evt)
{
    int n = 0;
    for (int i = 0; i < rec.n; ++i) {
        if (rec.evts[i].event == evt) {
            n++;
        }
    }
    return n;
}

static void expect(int cond, const char *what)
{
    if (cond) {
        printf("  PASS  %s\n", what);
    } else {
        printf("  FAIL  %s\n", what);
        rec.failures++;
    }
}

static void dump(void)
{
    for (int i = 0; i < rec.n; ++i) {
        printf("        [%3lu] %-12s %-12s dur=%lu rep=%u\n",
               (unsigned long)rec.evts[i].timestamp_ms,
               input_key_name(rec.evts[i].key),
               input_event_name(rec.evts[i].event),
               (unsigned long)rec.evts[i].duration_ms,
               rec.evts[i].repeat_count);
    }
}

static void at(input_fsm_t *f, uint32_t t)
{
    input_fsm_set_time(f, t);
    input_fsm_tick(f, cb, NULL);
}

static void press(input_fsm_t *f, input_key_t k, uint32_t t)
{
    input_fsm_set_time(f, t);
    input_fsm_feed(f, k, true, cb, NULL);
}

static void release(input_fsm_t *f, input_key_t k, uint32_t t)
{
    input_fsm_set_time(f, t);
    input_fsm_feed(f, k, false, cb, NULL);
}

static input_fsm_t make_fsm(input_click_mode_t mode)
{
    input_fsm_t f;
    input_fsm_config_t c = input_fsm_default_config();
    c.long_press_ms = 600;
    c.repeat_delay_ms = 400;
    c.repeat_interval_ms = 120;
    c.double_click_ms = 300;
    c.click_mode = mode;
    input_fsm_init(&f, &c);
    return f;
}

static void test_short_click(void)
{
    printf("\n[1] 短按 => PRESS + RELEASE + CLICK\n");
    reset();
    input_fsm_t f = make_fsm(INPUT_CLICK_IMMEDIATE);
    at(&f, 0);            /* 首次 tick 建立基准 */
    press(&f, INPUT_KEY_A, 100);
    release(&f, INPUT_KEY_A, 180);
    at(&f, 181);
    dump();
    expect(count(INPUT_EVT_PRESS) == 1, "恰好一次 PRESS");
    expect(count(INPUT_EVT_RELEASE) == 1, "恰好一次 RELEASE");
    expect(count(INPUT_EVT_CLICK) == 1, "恰好一次 CLICK");
    expect(rec.evts[1].duration_ms == 80, "duration_ms == 80");
    expect(count(INPUT_EVT_LONG_PRESS) == 0, "不产生长按");
}

static void test_long_press(void)
{
    printf("\n[2] 长按 900ms => LONG_PRESS，无 CLICK，有连发\n");
    reset();
    input_fsm_t f = make_fsm(INPUT_CLICK_IMMEDIATE);
    at(&f, 0);
    press(&f, INPUT_KEY_A, 100);
    at(&f, 699);
    at(&f, 700);          /* 长按阈值 600 */
    at(&f, 1099);         /* 首次连发窗口还没到 */
    at(&f, 1100);         /* 首次连发：700 + 400 */
    at(&f, 1220);         /* 间隔 120 */
    release(&f, INPUT_KEY_A, 1300);
    dump();
    expect(count(INPUT_EVT_LONG_PRESS) == 1, "长按只发一次");
    expect(count(INPUT_EVT_CLICK) == 0, "长按抬起不发 CLICK");
    expect(count(INPUT_EVT_REPEAT) >= 2, "产生了连发");
}

static void test_double_immediate(void)
{
    printf("\n[3] IMMEDIATE 模式双击 => CLICK*2 + DOUBLE_CLICK\n");
    reset();
    input_fsm_t f = make_fsm(INPUT_CLICK_IMMEDIATE);
    at(&f, 0);
    press(&f, INPUT_KEY_A, 100); release(&f, INPUT_KEY_A, 130);
    press(&f, INPUT_KEY_A, 200); release(&f, INPUT_KEY_A, 230);
    at(&f, 231);
    dump();
    expect(count(INPUT_EVT_CLICK) == 1, "第一次短按发 CLICK");
    expect(count(INPUT_EVT_DOUBLE_CLICK) == 1, "第二次短按发 DOUBLE_CLICK");
}

static void test_double_wait_mode(void)
{
    printf("\n[4] WAIT_DOUBLE 模式双击 => 只有 DOUBLE_CLICK，无 CLICK\n");
    reset();
    input_fsm_t f = make_fsm(INPUT_CLICK_WAIT_DOUBLE);
    at(&f, 0);
    press(&f, INPUT_KEY_A, 100); release(&f, INPUT_KEY_A, 130);
    at(&f, 200);          /* 窗口内第二次按下 */
    press(&f, INPUT_KEY_A, 200); release(&f, INPUT_KEY_A, 230);
    at(&f, 600);          /* 越过窗口，确认不会补发 CLICK */
    dump();
    expect(count(INPUT_EVT_CLICK) == 0, "不发 CLICK（避免确认两次）");
    expect(count(INPUT_EVT_DOUBLE_CLICK) == 1, "发一次 DOUBLE_CLICK");
}

static void test_wait_single(void)
{
    printf("\n[5] WAIT_DOUBLE 模式单击 => 窗口后补发一次 CLICK\n");
    reset();
    input_fsm_t f = make_fsm(INPUT_CLICK_WAIT_DOUBLE);
    at(&f, 0);
    press(&f, INPUT_KEY_A, 100); release(&f, INPUT_KEY_A, 130);
    at(&f, 429);
    expect(count(INPUT_EVT_CLICK) == 0, "窗口内不提前发");
    at(&f, 431);
    dump();
    expect(count(INPUT_EVT_CLICK) == 1, "窗口后补发 CLICK");
}

static void test_power_on_level(void)
{
    printf("\n[6] 上电时按键已按住 => 不误报按下\n");
    reset();
    input_fsm_t f = make_fsm(INPUT_CLICK_IMMEDIATE);
    input_fsm_set_time(&f, 0);
    input_fsm_set_level(&f, INPUT_KEY_B, true); /* 驱动层设置的初值 */
    at(&f, 50);
    dump();
    expect(rec.n == 0, "上电电平不产生任何事件");
}

static void test_key_enum(void)
{
    printf("\n[0] 按键枚举：8 个玩法键，值不可重排\n");
    expect(INPUT_KEY_MAX == 8, "玩法键共 8 个（A/B/AUX1/AUX2/四向）");
    expect(INPUT_KEY_AUX2 == 7, "AUX2 固定为 7");
    expect(INPUT_KEY_A == 0 && INPUT_KEY_B == 1 && INPUT_KEY_AUX == 2,
           "A/B/AUX 值未变（0/1/2）");
    expect(strcmp(input_key_name(INPUT_KEY_AUX2), "AUX2") == 0, "AUX2 打印名");
    expect(strcmp(input_key_name(INPUT_KEY_NONE), "NONE") == 0, "越界回落 NONE");
    for (int key = INPUT_KEY_NONE; key <= INPUT_KEY_MAX; ++key) {
        bool expected = key == INPUT_KEY_UP || key == INPUT_KEY_DOWN ||
                        key == INPUT_KEY_LEFT || key == INPUT_KEY_RIGHT;
        expect(input_key_is_direction((input_key_t)key) == expected,
               "只有四向键能索引方向表");
    }
}

static void test_all_key_events(void)
{
    for (int key = INPUT_KEY_A; key < INPUT_KEY_MAX; ++key) {
        reset();
        input_fsm_t f = make_fsm(INPUT_CLICK_IMMEDIATE);
        at(&f, 0);
        press(&f, (input_key_t)key, 100);
        at(&f, 700);
        at(&f, 1100);
        at(&f, 1220);
        release(&f, (input_key_t)key, 1300);
        expect(count(INPUT_EVT_PRESS) == 1, "每个逻辑键一次 PRESS");
        expect(count(INPUT_EVT_RELEASE) == 1, "每个逻辑键一次 RELEASE");
        expect(count(INPUT_EVT_REPEAT) > 0, "每个逻辑键有 REPEAT");
        for (int i = 0; i < rec.n; ++i)
            expect(rec.evts[i].key == key, "事件键值与输入一致");
    }
}

int main(void)
{
    test_key_enum();
    test_all_key_events();
    test_short_click();
    test_long_press();
    test_double_immediate();
    test_double_wait_mode();
    test_wait_single();
    test_power_on_level();

    printf("\n===== %s: %d failure(s) =====\n",
           rec.failures ? "FAILED" : "ALL PASSED", rec.failures);
    return rec.failures ? 1 : 0;
}
