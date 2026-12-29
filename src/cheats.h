// SPDX-License-Identifier: GPL-3.0-or-later
// Player cheats, FD-CHEAT-01. Off at every start; never written to saves or settings.
#pragma once
#include <climits>

class Cheats {
public:
	static const int rows = 4;
	static const char *label(int row) {
		static const char *const names[rows] = {"Invincibility", "Instant Magic", "Infinite Gold", "Experience"};
		return names[row];
	}
	const char *value(int row) const {
		static const char *const times[4] = {"Normal", "2x", "5x", "10x"};
		return row == 3 ? times[exp_step] : on[row] ? "On" : "Off";
	}
	// One menu press. Switching gold off gives the player's own gold back at once.
	void change(int row, int direction, int &gold) {
		if (row == 3) { exp_step = (exp_step + (direction < 0 ? 3 : 1)) % 4; return; }
		on[row] = !on[row];
		if (row == 2 && !on[2] && holding) { settle(gold); gold = own_gold; holding = false; redraw_gold = true; }
	}
	bool invincible() const { return on[0]; }
	int experience(int amount) const {
		static const int times[4] = {1, 2, 5, 10};
		return amount > 99999 / times[exp_step] && exp_step ? 99999 : amount * times[exp_step];
	}
	// Once per game frame. Returns true when the gold shown must jump instead of counting there.
	bool tick(int &life, int life_max, int &magic, int magic_cost, int &gold) {
		// Life taken by a script, not by a hit. Exactly 0 is how the story ends a failed quest, so it stands.
		if (on[0] && life != 0 && life < last_life) life = last_life < life_max ? last_life : life_max;
		last_life = on[0] ? life : 0;
		if (on[1] && magic < magic_cost) magic = magic_cost;
		if (on[2]) {
			const int before = gold;
			if (holding) settle(gold);
			else { own_gold = gold; holding = true; }
			gold = shown_gold = own_gold > 99999 ? own_gold : 99999;
			if (gold != before) redraw_gold = true;
		}
		const bool jump = redraw_gold;
		redraw_gold = false;
		return jump;
	}
	// Saves hold the player's own gold, not the cheat's.
	void before_save(int &gold) { if (holding) { settle(gold); gold = own_gold; } }
	void after_save(int &gold) { if (holding) gold = shown_gold = own_gold > 99999 ? own_gold : 99999; }
	// A game was loaded or started: what was remembered belongs to the previous one.
	void forget() { holding = false; last_life = 0; }
	// Another quest was opened: all cheats go off (user decision, 2026-12-27).
	void all_off() { *this = Cheats(); }

private:
	// Purchases are free; anything earned is the player's to keep.
	void settle(int gold) {
		if (gold <= shown_gold) return;
		const int earned = gold - shown_gold;
		own_gold = own_gold > INT_MAX - earned ? INT_MAX : own_gold + earned;
	}
	bool on[3] = {false, false, false}, holding = false, redraw_gold = false;
	int exp_step = 0, last_life = 0, own_gold = 0, shown_gold = 0;
};
inline Cheats &cheats() { static Cheats state; return state; }
