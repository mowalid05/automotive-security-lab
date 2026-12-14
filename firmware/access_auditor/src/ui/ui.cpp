#include "ui.h"

#include "apps/apps.h"

namespace ui {

namespace {
Fn g_pending = nullptr;
Fn g_tick = nullptr;
Fn g_exit = nullptr;
lv_obj_t* g_keyboard = nullptr;

void onBack(lv_event_t*) { navigate(apps::openHome); }

void onKeyboardDone(lv_event_t* e) {
  lv_obj_t* kb = lv_event_get_target(e);
  lv_obj_t* ta = lv_keyboard_get_textarea(kb);
  if (ta) lv_obj_clear_state(ta, LV_STATE_FOCUSED);
  lv_obj_add_flag(kb, LV_OBJ_FLAG_HIDDEN);
}

void onTextareaFocus(lv_event_t* e) {
  if (!g_keyboard) return;
  lv_keyboard_set_textarea(g_keyboard, lv_event_get_target(e));
  lv_obj_clear_flag(g_keyboard, LV_OBJ_FLAG_HIDDEN);
  lv_obj_move_foreground(g_keyboard);
}
}  // namespace

void navigate(Fn openScreen) { g_pending = openScreen; }

void service() {
  if (g_pending) {
    Fn next = g_pending;
    g_pending = nullptr;
    if (g_exit) g_exit();
    g_exit = nullptr;
    g_tick = nullptr;
    next();
  }
  if (g_tick) g_tick();
}

void setTick(Fn tick) { g_tick = tick; }
void setExitHook(Fn onExit) { g_exit = onExit; }
void goHome() { navigate(apps::openHome); }

lv_obj_t* newScreen(const char* title, bool backButton) {
  lv_obj_t* scr = lv_obj_create(nullptr);
  lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t* header = lv_obj_create(scr);
  lv_obj_set_size(header, 320, 32);
  lv_obj_set_pos(header, 0, 0);
  lv_obj_set_style_radius(header, 0, 0);
  lv_obj_set_style_pad_all(header, 0, 0);
  lv_obj_set_style_border_width(header, 0, 0);
  lv_obj_set_style_bg_color(header, lv_palette_darken(LV_PALETTE_BLUE_GREY, 3), 0);
  lv_obj_clear_flag(header, LV_OBJ_FLAG_SCROLLABLE);
  if (backButton) {
    lv_obj_t* back = lv_btn_create(header);
    lv_obj_set_size(back, 44, 28);
    lv_obj_align(back, LV_ALIGN_LEFT_MID, 2, 0);
    lv_obj_add_event_cb(back, onBack, LV_EVENT_CLICKED, nullptr);
    lv_obj_t* l = lv_label_create(back);
    lv_label_set_text(l, LV_SYMBOL_LEFT);
    lv_obj_center(l);
  }
  lv_obj_t* t = lv_label_create(header);
  lv_label_set_text(t, title);
  lv_obj_align(t, backButton ? LV_ALIGN_LEFT_MID : LV_ALIGN_CENTER, backButton ? 54 : 0, 0);

  lv_obj_t* content = lv_obj_create(scr);
  lv_obj_set_size(content, 320, 208);
  lv_obj_set_pos(content, 0, 32);
  lv_obj_set_style_radius(content, 0, 0);
  lv_obj_set_style_border_width(content, 0, 0);
  lv_obj_set_style_pad_all(content, 6, 0);
  lv_obj_set_style_pad_row(content, 6, 0);
  lv_obj_set_flex_flow(content, LV_FLEX_FLOW_COLUMN);

  g_keyboard = lv_keyboard_create(scr);
  lv_obj_set_size(g_keyboard, 320, 120);
  lv_obj_align(g_keyboard, LV_ALIGN_BOTTOM_MID, 0, 0);
  lv_obj_add_flag(g_keyboard, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_event_cb(g_keyboard, onKeyboardDone, LV_EVENT_READY, nullptr);
  lv_obj_add_event_cb(g_keyboard, onKeyboardDone, LV_EVENT_CANCEL, nullptr);

  lv_scr_load_anim(scr, LV_SCR_LOAD_ANIM_NONE, 0, 0, true);  // deletes the old screen
  return content;
}

lv_obj_t* label(lv_obj_t* parent, const char* text, const lv_font_t* font) {
  lv_obj_t* l = lv_label_create(parent);
  lv_label_set_text(l, text);
  if (font) lv_obj_set_style_text_font(l, font, 0);
  return l;
}

lv_obj_t* wrapLabel(lv_obj_t* parent, const char* text) {
  lv_obj_t* l = label(parent, text);
  lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(l, lv_pct(100));
  return l;
}

lv_obj_t* button(lv_obj_t* parent, const char* text, lv_event_cb_t cb, void* user) {
  lv_obj_t* b = lv_btn_create(parent);
  lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, user);
  lv_obj_t* l = lv_label_create(b);
  lv_label_set_text(l, text);
  lv_obj_center(l);
  return b;
}

lv_obj_t* row(lv_obj_t* parent) {
  lv_obj_t* r = lv_obj_create(parent);
  lv_obj_set_size(r, lv_pct(100), LV_SIZE_CONTENT);
  lv_obj_set_style_pad_all(r, 0, 0);
  lv_obj_set_style_border_width(r, 0, 0);
  lv_obj_set_style_bg_opa(r, LV_OPA_TRANSP, 0);
  lv_obj_set_style_pad_column(r, 6, 0);
  lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_clear_flag(r, LV_OBJ_FLAG_SCROLLABLE);
  return r;
}

lv_color_t riskColor(auditcore::Risk r) {
  switch (r) {
    case auditcore::Risk::High: return lv_palette_main(LV_PALETTE_RED);
    case auditcore::Risk::Medium: return lv_palette_main(LV_PALETTE_AMBER);
    case auditcore::Risk::Low: return lv_palette_main(LV_PALETTE_GREEN);
    default: return lv_palette_main(LV_PALETTE_GREY);
  }
}

void attachKeyboard(lv_obj_t* textarea) {
  lv_obj_add_event_cb(textarea, onTextareaFocus, LV_EVENT_FOCUSED, nullptr);
}

}  // namespace ui
