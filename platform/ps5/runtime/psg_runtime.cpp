// SPDX-License-Identifier: GPL-3.0-or-later
// Application side of the PSG start-up code. With the PSG package its
// app_crt and app_heap replace FreeDink's app_crt.cpp and allocator.cpp;
// this file keeps the hooks the engine calls.
#include "../data_root.h"
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>
#include "SDL.h"

extern "C" {
// 128 MiB is the package default. FreeDink's own allocator allowed 512 MiB of
// pools plus direct mappings, and large D-Mods rely on more than the default.
extern const size_t ps5_opengl_heap_size;
const size_t ps5_opengl_heap_size = 512ul << 20;

size_t ps5_opengl_heap_live_bytes(void);
int sceSystemServiceLoadExec(const char *path, const char **arguments);

// Original MIDI instruments (FD-AUD-02). The player supplies the bank; without a usable one, music stays with Timidity.
// SDL_mixer forgets Mix_SetSoundFonts at every Mix_CloseAudio, but reads this variable each time.
void freedink_music_setup(void) {
	SDL_setenv("SDL_SOUNDFONTS", FD_DATA_PATH("/soundfont/dink.sf2"), 1);
}

void fd_checkpoint(const char *s) {
	const size_t n = strlen(s);
	(void)write(2, s, n);
	const int fd = open(FD_DATA_PATH("/startup.log"), O_WRONLY | O_CREAT | O_APPEND, 0666);
	if (fd >= 0) {
		(void)write(fd, s, n);
		close(fd);
	}
}

void ps5_memory_checkpoint(const char *context) {
	static Uint32 last;
	const Uint32 now = SDL_GetTicks();
	if (last && now - last < 5000) return;
	last = now ? now : 1;
	char line[256];
	const int n = snprintf(line, sizeof line, "%u heap_live=%zu context=%.120s\n", (unsigned)now,
		ps5_opengl_heap_live_bytes(), context ? context : "(null)");
	const int fd = open(FD_DATA_PATH("/memory-performance.log"), O_WRONLY | O_CREAT | O_APPEND, 0666);
	if (fd >= 0) {
		if (n > 0) (void)write(fd, line, n < (int)sizeof line ? n : sizeof line - 1);
		close(fd);
	}
}

// Keep strdup on the application heap; the libc module's own heap is small.
char *__wrap_strdup(const char *s) {
	if (!s) return nullptr;
	const size_t n = strlen(s) + 1;
	char *copy = static_cast<char *>(malloc(n));
	if (copy) memcpy(copy, s, n);
	return copy;
}

// libarchive calls this function; the console only exports the variable.
extern int __mb_cur_max;
int ___mb_cur_max(void) { return __mb_cur_max; }

void freedink_native_exit(void) {
	fd_checkpoint("07 requesting native shell exit\n");
	(void)sceSystemServiceLoadExec("exit", nullptr);
	fd_checkpoint("08 shell exit request returned; waiting for closure\n");
}
}
