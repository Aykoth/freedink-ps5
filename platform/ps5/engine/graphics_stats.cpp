// SPDX-License-Identifier: GPL-3.0-or-later
#ifdef FREEDINK_ACCELERATED
#include "graphics_stats.h"
#include "../data_root.h"
#include <cstdarg>
#include <cstdio>
#include <cstring>

#ifdef FREEDINK_PSG_RUNTIME
extern "C" size_t ps5_opengl_heap_live_bytes(void);
static size_t heap_bytes() { return ps5_opengl_heap_live_bytes(); }
#else
static size_t heap_bytes() { return 0; }
#endif

namespace {
const unsigned kWindow = 600;
struct Sum {
	Uint64 total, worst;
	void add(Uint64 v) { total += v; if (v > worst) worst = v; }
};
char name[32] = "none";
unsigned frames, late, errors;
Uint64 previous, steps[STEPS]; unsigned slow;
Sum interval, convert, upload, draw, present;

double ms(Uint64 ticks) { return ticks * 1000.0 / SDL_GetPerformanceFrequency(); }

void clear_window() {
	frames = late = 0;
	interval = convert = upload = draw = present = Sum();
}
}

void graphics_log(const char *format, ...) {
	char line[600];
	va_list args;
	va_start(args, format);
	vsnprintf(line, sizeof line, format, args);
	va_end(args);
	fprintf(stderr, "[graphics] %s\n", line);
	if (FILE *f = fopen(FD_DATA_PATH("/graphics.log"), "a")) {
		fprintf(f, "%u %s\n", (unsigned)SDL_GetTicks(), line);
		fclose(f);
	}
}

GraphicsTimer::~GraphicsTimer() { steps[step] += SDL_GetPerformanceCounter() - start; }

void graphics_stats_reset(const char *renderer_name) {
	snprintf(name, sizeof name, "%s", renderer_name ? renderer_name : "unknown");
	clear_window();
	errors = 0;
	previous = 0;
}

void graphics_stats_flush() {
	if (!frames) return;
	graphics_log("renderer=%s frames=%u interval=%.2f/%.2f convert=%.3f/%.3f upload=%.3f/%.3f "
		"draw=%.3f/%.3f present=%.2f/%.2f ms(avg/max) over20ms=%u errors=%u heap=%zu",
		name, frames, ms(interval.total) / frames, ms(interval.worst),
		ms(convert.total) / frames, ms(convert.worst), ms(upload.total) / frames, ms(upload.worst),
		ms(draw.total) / frames, ms(draw.worst), ms(present.total) / frames, ms(present.worst),
		late, errors, heap_bytes());
	clear_window();
}

void graphics_stats_frame(const GraphicsFrame &f) {
	const Uint64 before = previous;
	previous = f.presented;
	if (!before) return; // the first frame has no interval
	const Uint64 gap = f.presented - before;
	interval.add(gap);
	if (ms(gap) > 60.0 && ++slow <= 300) {
		double t[STEPS];
		for (int i = 0; i < STEPS; i++) t[i] = ms(steps[i]);
		graphics_log("slow frame %.0f: screen=%.0f (map=%.0f music=%.0f ground=%.0f wait=%.0f sprites=%.0f near=%.0f script=%.0f) files=%.0f load=%.0f draw=%.0f free=%.0f read=%.0f present=%.0f",
			ms(gap), t[STEP_SCREEN], t[STEP_MAP], t[STEP_MUSIC], t[STEP_GROUND], t[STEP_WAIT], t[STEP_ART], t[STEP_NEAR],
			t[STEP_SCRIPT], t[STEP_FILES], t[STEP_LOAD], t[STEP_DRAW], t[STEP_FREE], t[STEP_READ], ms(f.presented - f.drawn));
		previous = 0;
	}
	memset(steps, 0, sizeof steps);
	if (ms(gap) > 20.0) ++late;
	convert.add(f.converted - f.start);
	upload.add(f.uploaded - f.converted);
	draw.add(f.drawn - f.uploaded);
	present.add(f.presented - f.drawn);
	if (++frames < kWindow) return;
	graphics_stats_flush();
	previous = 0; // leave the time spent writing out of the next interval
}

void graphics_stats_error(const char *message) {
	if (++errors <= 10) graphics_log("frame error %u: %s", errors, message);
}
#endif
