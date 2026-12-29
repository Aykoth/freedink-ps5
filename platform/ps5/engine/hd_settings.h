// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
void hd_audio_settings_load();
bool hd_audio_settings_save();
bool hd_truecolor_wanted();
void hd_video_settings_load();
bool hd_video_settings_set(bool truecolor);
// 4K output, from the next start. The first start in 4K is a trial: unless the player keeps it, the one after is 1080p again.
bool hd_4k_begin();         // once per run: does the console send 4K to the TV?
void hd_4k_works();         // the first pictures were shown
void hd_4k_failed();
bool hd_4k_running();
bool hd_output_automatic();
bool hd_output_set(bool automatic);
