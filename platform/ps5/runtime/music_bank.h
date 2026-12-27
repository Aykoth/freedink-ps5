// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <vector>
// Converts the DLS music bank that ships with Dink Smallwood HD into the SF2 form FluidSynth reads.
// Returns false, leaving no usable output, when the data is damaged or not of the expected form.
bool music_bank_convert(const std::vector<uint8_t> &dls, std::vector<uint8_t> &sf2);
// Creates soundfont/dink.sf2 from the player's own files, once. An existing bank is never touched.
// The result is kept only if it is the bank that was qualified; otherwise music falls back to Timidity.
void music_bank_prepare(void);
