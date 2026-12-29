// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Quick save, FD-QUICK-01: one extra save per quest beside its ten, never one that scripts offer.
enum { QUICK_SLOT = 900 };
bool quick_exists();
// From the pause menu: asked for now, saved as soon as the menu's script has let go of the player.
void quick_save_soon();
// The open pause menu's own way to load, with the quick save as the answer.
void quick_load_from_menu();
// Once per frame after the buttons are read: L3 held saves, R3 held loads.
void quick_tick();
