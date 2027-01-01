// SPDX-License-Identifier: GPL-3.0-or-later
// Problem reports, FD-REPORT-01. The last minute of play stays in memory: one short line 30 times a second, no file, no
// allocation. It reaches the disk only when the player asks (pause menu > Report a Problem) or the game crashes or freezes.
// scripts/read-report.py reads the result.
#pragma once
#include <string>
#define FREEDINK_RELEASE "1.0.1"

// Once the drive is known: keeps what an earlier crash or freeze left behind, then watches for the next one.
void problem_report_start();
// Once per pass of the main loop. paused: the pause menu is open, so the minute before it stays.
void problem_report_frame(bool paused);
// Writes reports/report-DATE.txt. Its name, or empty if it could not be written.
std::string problem_report_write();
