// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>

// Row order is also the factory raw-button order: Cross, Circle, Square,
// Triangle, Touchpad. Options and movement are deliberately not editable.
enum { HD_CONTROLLER_ROWS = 5 };
bool hd_base_campaign();
int hd_controller_button(int row);
bool hd_controller_assign_row(int row, int raw, const char *path = nullptr);
bool hd_controller_restore(const char *path = nullptr);
// Legacy base-campaign pause-menu assignment, using the same profile.
bool hd_controller_assign(int raw, int action, const char *path = nullptr);
void hd_controller_load(const char *path = nullptr);
void hd_controller_apply();

// One-shot physical-button capture. Opening Cross must be released before
// any assignment is accepted. Options cancels; Circle is assignable here.
enum class HdCaptureResult { Waiting, Rejected, Assigned, Cancelled, SaveFailed };
struct HdGamepadCapture {
    int row = -1;
    bool waiting_release = false;
    bool active() const { return row >= 0; }
    void begin(int action_row);
    void cancel();
    HdCaptureResult update(uint32_t held, uint32_t pressed, bool keyboard_cancel,
                           const char *path = nullptr);
};

// Physical menu edges, independent of the gameplay assignment table.
extern uint32_t hd_physical_held;
extern uint32_t hd_physical_pressed;
extern bool hd_cross_pressed;
extern bool hd_circle_pressed;
extern bool hd_circle_used;    // it closed a menu: no magic until it is released
extern bool hd_options_pressed;
extern bool hd_any_button_pressed;
