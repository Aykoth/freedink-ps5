// SPDX-License-Identifier: GPL-3.0-or-later
// Renderer selection and frame timing, appended to graphics.log in the data root.
// One line per 600 frames: writing per frame would disturb what it measures.
#pragma once
#include "SDL.h"

struct GraphicsFrame { Uint64 start, converted, uploaded, drawn, presented; };

void graphics_log(const char *format, ...);
void graphics_stats_reset(const char *renderer_name);
void graphics_stats_frame(const GraphicsFrame &frame);
void graphics_stats_error(const char *message);
void graphics_stats_flush();

// What a slow frame was spent on. Steps inside other steps count in both.
enum GraphicsStep { STEP_MAP, STEP_MUSIC, STEP_GROUND, STEP_WAIT, STEP_FILES, STEP_ART, STEP_LOAD, STEP_NEAR, STEP_SCRIPT, STEP_SCREEN, STEP_DRAW, STEP_FREE, STEP_READ, STEPS };
struct GraphicsTimer {
	GraphicsStep step; Uint64 start;
	GraphicsTimer(GraphicsStep s) : step(s), start(SDL_GetPerformanceCounter()) {}
	~GraphicsTimer();
};
