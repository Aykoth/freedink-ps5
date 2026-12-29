// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Buttons for add-ons that use the keyboard, FD-KEYS-01. An add-on's story/key-N script runs when the key with Windows
// code N is pressed; each gets a free button of the controller. button7 to button10 count as codes 1007 to 1010.
#include <string>
#include <vector>
struct QuestKey { int code; int button; };    // button: 0 none, 1 L1, 2 R1, 3 L2, 4 R2
enum { QUEST_BUTTONS = 5 };
// Of the quest that is open now; empty in the campaign.
const std::vector<QuestKey> &quest_keys();
std::string quest_key_name(int code);
const char *quest_button_name(int button);
// The next or previous button for one key; the key that had it gets the old one. False when it could not be stored.
bool quest_key_turn(size_t index, int direction);
// From the pause menu: as if the key were pressed once, as soon as the player is free.
void quest_key_soon(int code);
// The code whose button is down, or 0. For brain_keyboard, when the player may act.
int quest_key_down();
// SDL's key number as Windows' (0: not one that scripts use).
int quest_windows_code(int scancode, int keycode);
