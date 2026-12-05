#include "carrier.h"
#include "namecard.h"
#include "secrets.h"
#include "ics_parse.h"
#include "idle_gate.h"
#include "lunar.h"
#include "menu_model.h"
#include "passport_cfg.h"
#include "pitch.h"
#include "pomo.h"
#include "snake.h"

#include <assert.h>
#include <string.h>

static void test_menu(void)
{
    menu_item_t items[] = {
        {1, MENU_KIND_ACTION, 1, 0, 0, 0},
        {2, MENU_KIND_TOGGLE, 0, 0, 1, 1},
        {3, MENU_KIND_NUMBER, 1, 20, 100, 20},
        {4, MENU_KIND_ENUM, 1, 0, 2, 1},
        {5, MENU_KIND_TEXT, 1, 0, 0, 0},
    };
    menu_state_t state;
    assert(menu_load(&state, items, 5));
    assert(menu_visible_count(&state) == 4);
    assert(state.cursor == 0);
    menu_event_t ev = menu_handle(&state, MENU_IN_DOWN, 0);
    assert(ev.kind == MENU_EV_REDRAW);
    assert(state.cursor == 2);
    ev = menu_handle(&state, MENU_IN_UP, 0);
    assert(state.cursor == 0);
    ev = menu_handle(&state, MENU_IN_OK, 0);
    assert(ev.kind == MENU_EV_ACTIVATE && ev.id == 1);
    state.cursor = 2;
    ev = menu_handle(&state, MENU_IN_OK, 80);
    assert(ev.kind == MENU_EV_REDRAW && state.editing);
    ev = menu_handle(&state, MENU_IN_UP, 80);
    assert(ev.value == 100);
    ev = menu_handle(&state, MENU_IN_UP, 100);
    assert(ev.value == 100);
    ev = menu_handle(&state, MENU_IN_BACK, 80);
    assert(ev.kind == MENU_EV_REDRAW && !state.editing);
    ev = menu_handle(&state, MENU_IN_OK, 40);
    ev = menu_handle(&state, MENU_IN_DOWN, 40);
    assert(ev.value == 20);
    ev = menu_handle(&state, MENU_IN_OK, 40);
    assert(ev.kind == MENU_EV_CHANGED && ev.value == 20);
    state.cursor = 3;
    ev = menu_handle(&state, MENU_IN_OK, 2);
    ev = menu_handle(&state, MENU_IN_DOWN, 2);
    assert(ev.value == 1);
    ev = menu_handle(&state, MENU_IN_OK, 2);
    assert(ev.kind == MENU_EV_CHANGED && ev.value == 1);
    state.cursor = 3;
    ev = menu_handle(&state, MENU_IN_OK, 0);
    ev = menu_handle(&state, MENU_IN_UP, 0);
    assert(ev.value == 1);
    ev = menu_handle(&state, MENU_IN_DOWN, 1);
    ev = menu_handle(&state, MENU_IN_DOWN, 0);
    assert(ev.value == 2);
    ev = menu_handle(&state, MENU_IN_OK, 2);
    assert(ev.kind == MENU_EV_CHANGED);
    state.cursor = 0;
    ev = menu_handle(&state, MENU_IN_BACK, 0);
    assert(ev.kind == MENU_EV_BACK);
}

static void test_cfg(void)
{
    passport_cfg_t cfg;
    uint8_t blob[1024];
    size_t n = 0;
    cfg_defaults(&cfg);
    assert(cfg_app_enabled(&cfg, APP_SETTINGS));
    assert(cfg_app_enabled(&cfg, APP_BADGE));
    assert(cfg_set(&cfg, SET_ENABLE_BADGE, 0));
    assert(!cfg_app_enabled(&cfg, APP_BADGE));
    assert(cfg_set(&cfg, SET_BRIGHTNESS, 50));
    assert(cfg_get(&cfg, SET_BRIGHTNESS) == 40);
    assert(cfg_set(&cfg, SET_MEMO_SECONDS, 5));
    assert(cfg_get(&cfg, SET_MEMO_SECONDS) == 4 || cfg_get(&cfg, SET_MEMO_SECONDS) == 6);
    assert(cfg_set_text(&cfg, CFG_TEXT_CARRIER, "/AB12+.-", 8));
    assert(!cfg_set_text(&cfg, CFG_TEXT_CARRIER, "/AB12+.*", 8));
    assert(cfg_set_text(&cfg, CFG_TEXT_VIN, "5YJ3E1EA7KF000000", 17));
    assert(!cfg_set_text(&cfg, CFG_TEXT_VIN, "5YJ3E1EA7KF00000I", 17));
    assert(cfg_save(&cfg, blob, sizeof(blob), &n));
    passport_cfg_t loaded;
    assert(cfg_load(&loaded, blob, n));
    assert(loaded.brightness == cfg.brightness);
    assert(strcmp(loaded.carrier, "/AB12+.-") == 0);
    assert(!cfg_app_enabled(&loaded, APP_BADGE));
}

static void test_lunar(void)
{
    lunar_day_t day;
    assert(lunar_from_solar(2024, 2, 10, &day));
    assert(day.year == 2024 && day.month == 1 && day.day == 1 && !day.leap);
    assert(day.year_gan == 0 && day.year_zhi == 4);
    assert(day.month_gan == 2 && day.month_zhi == 2);
    assert(day.day_gan == 0 && day.day_zhi == 4);
    assert(day.jianchu == 2);
    assert(day.solar_term < 0);
    assert(lunar_from_solar(2024, 2, 4, &day));
    assert(day.solar_term == 2);
    assert(lunar_from_solar(2024, 4, 4, &day));
    assert(day.solar_term == 6);
    assert(lunar_from_solar(2023, 3, 22, &day));
    assert(day.year == 2023 && day.month == 2 && day.day == 1 && day.leap);
    assert(day.jianchu == 0);
    assert(lunar_from_solar(2025, 1, 29, &day));
    assert(day.year == 2025 && day.month == 1 && day.day == 1);
    assert(!lunar_from_solar(1899, 12, 31, &day));
    int yi[3], ji[3];
    lunar_jianchu_rule(0, yi, ji);
    assert(yi[0] == 2 && ji[0] == 7);
}

static void test_rest(void)
{
    assert(carrier_valid("/A1B2C3D"));
    assert(!carrier_valid("/A1B2C3"));
    assert(!carrier_valid("A1B2C3D8"));
    assert(code39_pattern('*') != NULL);
    assert(code39_pattern('/') != NULL);
    for (const char *p = code39_pattern('0'); *p; p++) {
        assert(*p == 'n' || *p == 'w');
    }
    int wide = 0;
    for (const char *p = code39_pattern('A'); *p; p++) wide += *p == 'w';
    assert(wide == 3);
    assert(code39_units("/AB+.-12") > 0);
    assert(pitch_step_q8(0) == 256);
    assert(pitch_step_q8(1) == 384);
    assert(pitch_source_index(512, 3) == 6);
    assert(pitch_output_frames(256, 100) == 100);
    assert(pitch_output_frames(512, 100) == 50);

    pomo_t pomo;
    pomo_start(&pomo, 1);
    assert(pomo.running && pomo.remaining_sec == 60);
    for (int i = 0; i < 59; i++) assert(pomo_tick(&pomo, 1, 1, 2, 4) == 0);
    assert(pomo_tick(&pomo, 1, 1, 2, 4) == 1);
    assert(pomo.phase == 1);
    pomo_toggle(&pomo);
    assert(pomo_tick(&pomo, 1, 1, 2, 4) == 0);

    snake_t snake;
    snake_init(&snake, 1);
    assert(snake.alive && snake.len == 3);
    assert(snake_step(&snake));
    snake_turn(&snake, 1);
    assert(snake.dir == 2);
    int guard = 0;
    while (snake.alive && guard++ < 400) snake_step(&snake);
    assert(!snake.alive);

    const char *ics =
        "BEGIN:VCALENDAR\n"
        "BEGIN:VEVENT\n"
        "SUMMARY:Clinic\n"
        "DTSTART:20241205T090000\n"
        "END:VEVENT\n"
        "BEGIN:VEVENT\n"
        "DTSTART;TZID=Asia/Taipei:20241206T150000\n"
        "SUMMARY:Round\n"
        "END:VEVENT\n"
        "END:VCALENDAR\n";
    cal_event_t events[4];
    int n = ics_parse(ics, events, 4);
    assert(n == 2);
    assert(strcmp(events[0].summary, "Clinic") == 0);
    assert(events[0].hour == 9 && events[0].day == 5);
    assert(cal_next_index(events, n, 2024, 12, 5, 10, 0) == 1);
    assert(cal_next_index(events, n, 2024, 12, 5, 8, 0) == 0);

    const char *utc =
        "BEGIN:VEVENT\nSUMMARY:Flight\nDTSTART:20260731T020000Z\nEND:VEVENT\n"
        "BEGIN:VEVENT\nSUMMARY:Late\nDTSTART:20260731T200000Z\nEND:VEVENT\n";
    n = ics_parse(utc, events, 4);
    assert(n == 2);
    assert(events[0].day == 31 && events[0].hour == 10 && events[0].minute == 0);
    assert(strcmp(events[0].summary, "Flight") == 0);
    assert(events[1].month == 8 && events[1].day == 1 && events[1].hour == 4);
    assert(secret_placeholder("PLACEHOLDER_SSID"));
    assert(secret_placeholder(""));
    assert(!secret_placeholder("home-ssid"));
    uint8_t ndef[144];
    size_t nlen = 0;
    assert(namecard_ntag_ndef(ndef, sizeof(ndef), &nlen));
    assert(nlen <= 144 && ndef[0] == 0x03 && ndef[nlen - 1] == 0xFE);
    assert(strstr(namecard_vcard(), "drctliao@theoneai.com.tw") != NULL);
    assert(strcmp(namecard_line(), "https://line.me/ti/p/o1bcPx9J_Q") == 0);

    idle_gate_t gate;
    idle_gate_arm(&gate, 30, 120);
    assert(gate.phase == 1 && gate.rearm_sec == 30 && !gate.idle_due && !gate.sleep_due);
    idle_gate_on_fire(&gate, 30, 120);
    assert(gate.idle_due && !gate.sleep_due && gate.phase == 2 && gate.rearm_sec == 90);
    idle_gate_on_fire(&gate, 30, 120);
    assert(gate.sleep_due && gate.phase == 0 && gate.rearm_sec == 0);
    idle_gate_arm(&gate, 0, 90);
    assert(gate.phase == 2 && gate.rearm_sec == 90);
    idle_gate_on_fire(&gate, 0, 90);
    assert(gate.sleep_due && gate.rearm_sec == 0);
    idle_gate_arm(&gate, 10, 10);
    idle_gate_on_fire(&gate, 10, 10);
    assert(gate.idle_due && gate.sleep_due && gate.rearm_sec == 0);
}

int main(void)
{
    test_menu();
    test_cfg();
    test_lunar();
    test_rest();
    return 0;
}
