#include "menu_model.h"

static int visible_at(const menu_state_t *state, int index)
{
    return index >= 0 && index < state->count && state->items[index].visible;
}

static int next_visible(const menu_state_t *state, int start, int delta)
{
    if (menu_visible_count(state) == 0) return -1;
    int index = start;
    for (int n = 0; n < state->count; n++) {
        index += delta;
        if (index < 0) index = state->count - 1;
        if (index >= state->count) index = 0;
        if (state->items[index].visible) return index;
    }
    return -1;
}

static void clamp_cursor(menu_state_t *state)
{
    if (!visible_at(state, state->cursor)) {
        state->cursor = next_visible(state, -1, 1);
    }
}

bool menu_load(menu_state_t *state, const menu_item_t *items, int count)
{
    if (state == NULL || count < 0 || count > MENU_MAX_ITEMS) return false;
    if (count > 0 && items == NULL) return false;
    state->count = count;
    state->editing = 0;
    state->draft = 0;
    state->cursor = 0;
    for (int i = 0; i < count; i++) state->items[i] = items[i];
    clamp_cursor(state);
    return true;
}

int menu_visible_count(const menu_state_t *state)
{
    int n = 0;
    for (int i = 0; i < state->count; i++) {
        if (state->items[i].visible) n++;
    }
    return n;
}

int menu_visible_pos(const menu_state_t *state)
{
    if (!visible_at(state, state->cursor)) return -1;
    int pos = 0;
    for (int i = 0; i < state->cursor; i++) {
        if (state->items[i].visible) pos++;
    }
    return pos;
}

int menu_nth_visible(const menu_state_t *state, int nth)
{
    int seen = 0;
    for (int i = 0; i < state->count; i++) {
        if (!state->items[i].visible) continue;
        if (seen == nth) return i;
        seen++;
    }
    return -1;
}

static int step_value(const menu_item_t *item, int value, int delta)
{
    if (item->kind == MENU_KIND_ENUM) {
        int span = (int)item->max_value - (int)item->min_value + 1;
        if (span <= 0) return item->min_value;
        int shifted = value - item->min_value;
        if (delta > 0) shifted = (shifted + 1) % span;
        else if (delta < 0) shifted = (shifted + span - 1) % span;
        return item->min_value + shifted;
    }
    int next = value + ((delta > 0) ? item->step : (delta < 0 ? -item->step : 0));
    if (next < item->min_value) next = item->min_value;
    if (next > item->max_value) next = item->max_value;
    return next;
}

menu_event_t menu_handle(menu_state_t *state, menu_input_t input, int current_value)
{
    menu_event_t event = {MENU_EV_NONE, 0, current_value};
    if (state == NULL || state->cursor < 0 || !visible_at(state, state->cursor)) {
        if (input == MENU_IN_BACK) event.kind = MENU_EV_BACK;
        return event;
    }
    menu_item_t *item = &state->items[state->cursor];
    event.id = item->id;

    if (state->editing) {
        if (input == MENU_IN_UP || input == MENU_IN_DOWN) {
            state->draft = step_value(item, state->draft, input == MENU_IN_UP ? 1 : -1);
            event.kind = MENU_EV_REDRAW;
            event.value = state->draft;
            return event;
        }
        if (input == MENU_IN_OK) {
            state->editing = 0;
            event.kind = MENU_EV_CHANGED;
            event.value = state->draft;
            return event;
        }
        if (input == MENU_IN_BACK) {
            state->editing = 0;
            event.kind = MENU_EV_REDRAW;
            event.value = current_value;
            return event;
        }
        return event;
    }

    if (input == MENU_IN_UP || input == MENU_IN_DOWN) {
        int moved = next_visible(state, state->cursor, input == MENU_IN_DOWN ? 1 : -1);
        if (moved >= 0 && moved != state->cursor) {
            state->cursor = moved;
            event.kind = MENU_EV_REDRAW;
            event.id = state->items[moved].id;
        }
        return event;
    }
    if (input == MENU_IN_BACK) {
        event.kind = MENU_EV_BACK;
        return event;
    }
    if (input != MENU_IN_OK) return event;

    if (item->kind == MENU_KIND_ACTION || item->kind == MENU_KIND_TEXT) {
        event.kind = item->kind == MENU_KIND_ACTION ? MENU_EV_ACTIVATE : MENU_EV_NONE;
        return event;
    }
    if (item->kind == MENU_KIND_TOGGLE) {
        event.kind = MENU_EV_CHANGED;
        event.value = current_value ? 0 : 1;
        return event;
    }
    state->editing = 1;
    state->draft = current_value;
    if (state->draft < item->min_value) state->draft = item->min_value;
    if (state->draft > item->max_value) state->draft = item->max_value;
    event.kind = MENU_EV_REDRAW;
    event.value = state->draft;
    return event;
}
