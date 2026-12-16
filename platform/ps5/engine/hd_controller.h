// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Row order is also the factory raw-button order: Cross, Circle, Square,
// Triangle, Touchpad. Options and movement are deliberately not editable.
enum { HD_CONTROLLER_ROWS = 5 };
bool hd_base_campaign();
int hd_controller_button(int row);
bool hd_controller_change(int row, int direction, const char *path = nullptr);
bool hd_controller_restore(const char *path = nullptr);
// Legacy base-campaign pause-menu assignment, using the same profile.
bool hd_controller_assign(int raw, int action, const char *path = nullptr);
void hd_controller_load(const char *path = nullptr);
void hd_controller_apply();

// Physical menu edges, independent of the gameplay assignment table.
extern bool hd_cross_pressed;
extern bool hd_circle_pressed;
extern bool hd_options_pressed;
extern bool hd_any_button_pressed;
