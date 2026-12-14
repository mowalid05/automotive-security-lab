// ui.h: small helpers shared by every app screen.
//
// Navigation is deferred: buttons call ui::navigate(openFn), and the switch
// happens in ui::service() from loop(), never inside an LVGL event callback.
// Each app may register an exit hook (stop radios, detach interrupts) and a
// tick function (its state machine, called every loop while it is shown).
#pragma once

#include <lvgl.h>

#include "replay_classifier.h"

namespace ui {

typedef void (*Fn)();

void navigate(Fn openScreen);
void service();  // call from loop(): runs a pending navigation, then the current tick
void setTick(Fn tick);
void setExitHook(Fn onExit);
void goHome();

// New screen with a header bar (title + optional back button). Returns the
// scrollable content area (flex column, 320x208).
lv_obj_t* newScreen(const char* title, bool backButton = true);

lv_obj_t* label(lv_obj_t* parent, const char* text, const lv_font_t* font = nullptr);
lv_obj_t* wrapLabel(lv_obj_t* parent, const char* text);  // full width, wraps
lv_obj_t* button(lv_obj_t* parent, const char* text, lv_event_cb_t cb, void* user = nullptr);
lv_obj_t* row(lv_obj_t* parent);  // flex row container, full width
lv_color_t riskColor(auditcore::Risk r);
void attachKeyboard(lv_obj_t* textarea);  // pops an on-screen keyboard on focus

}  // namespace ui
