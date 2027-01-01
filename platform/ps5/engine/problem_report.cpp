#include "../data_root.h"
// SPDX-License-Identifier: GPL-3.0-or-later
#ifdef FREEDINK_HD_INTERFACE
#include "problem_report.h"
#include "cheats.h"
#include "dinkc.h"
#include "game_choice.h"
#include "game_engine.h"
#include "game_state.h"
#include "graphics_stats.h"
#include "hd_controller.h"
#include "input.h"
#include "live_screen.h"
#include "live_sprites_manager.h"
#include "paths.h"
#include "SDL.h"
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <exception>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <sys/stat.h>
#include <ucontext.h>
#include <unistd.h>
#include <vector>

extern "C" __attribute__((noinline, used)) void problem_report_anchor() { __asm__ volatile(""); }

namespace {
enum { LINES = 1800, LINE = 176 };   // 60 s at 30 lines a second
char record[LINES][LINE];
volatile unsigned recorded = 0;      // raised after its line is complete
volatile unsigned beats = 0;         // passes of the main loop
int crash_file = -1;
pthread_t main_thread;
uintptr_t stack_top = 0;
volatile sig_atomic_t stall_answered = 0, stalled = 0;

// For signal handlers: write() only.
void raw(const char *text, int length) {
	if (length > 0 && crash_file >= 0) (void)!write(crash_file, text, size_t(length));
}
void raw_record(unsigned lines) {
	const unsigned count = recorded;
	if (lines > count) lines = count;
	for (unsigned i = count - lines; i != count; ++i) raw(record[i % LINES], int(strnlen(record[i % LINES], LINE)));
}
long long from_anchor(uintptr_t address) { return (long long)(address - reinterpret_cast<uintptr_t>(&problem_report_anchor)); }
// Addresses as offsets from the anchor; scripts/read-report.py turns them into names.
void raw_address(const char *kind, uintptr_t address) {
	char line[80];
	raw(line, snprintf(line, sizeof line, "FD_%s anchor%+lld\n", kind, from_anchor(address)));
}
// Words on the stack that point into the program: the callers, newest first, with some stale ones between them.
void raw_stack(uintptr_t from) {
	int found = 0;
	for (uintptr_t at = from & ~uintptr_t(7); at + 8 <= stack_top && found < 80; at += 8) {
		const uintptr_t word = *reinterpret_cast<const uintptr_t *>(at);
		const long long offset = from_anchor(word);
		if (offset > -(64LL << 20) && offset < (64LL << 20)) { raw_address("STACK", word); ++found; }
	}
}
void registers(void *context, uintptr_t &pc, uintptr_t &sp) {
	const auto &m = static_cast<const ucontext_t *>(context)->uc_mcontext;
#ifdef __linux__
	pc = uintptr_t(m.gregs[REG_RIP]); sp = uintptr_t(m.gregs[REG_RSP]);
#else
	pc = uintptr_t(m.mc_rip); sp = uintptr_t(m.mc_rsp);
#endif
}
void pass_to_system(int signal) {
	struct sigaction action;
	memset(&action, 0, sizeof action);
	action.sa_handler = SIG_DFL;
	sigemptyset(&action.sa_mask);
	sigaction(signal, &action, nullptr);
}
void on_fault(int signal, siginfo_t *info, void *context) {
	static volatile sig_atomic_t entered = 0;
	pass_to_system(signal); // returning repeats the fault, now with the system's handling
	if (entered++) return;
	uintptr_t pc, sp;
	registers(context, pc, sp);
	char line[120];
	const bool main = pthread_equal(pthread_self(), main_thread);
	raw(line, snprintf(line, sizeof line, "FD_CRASH signal=%d address=%p thread=%s\n", signal, info ? info->si_addr : nullptr, main ? "main" : "other"));
	raw_address("PC", pc);
	raw_record(300);
	if (main) raw_stack(sp); // last: a damaged stack must not cost the lines above
	}
void on_terminate() {
	const char *reason = "no exception";
	try { if (auto e = std::current_exception()) std::rethrow_exception(e); }
	catch (const std::exception &e) { reason = e.what(); }
	catch (...) { reason = "unknown exception"; }
	char line[300];
	raw(line, SDL_min(int(sizeof line) - 1, snprintf(line, sizeof line, "FD_TERMINATE %.200s\n", reason)));
	abort();
}
void on_stall(int, siginfo_t *, void *context) {
	const int error = errno;
	uintptr_t pc, sp;
	registers(context, pc, sp);
	raw_address("PC", pc);
	raw_stack(sp);
	stall_answered = 1;
	errno = error;
}
// A freeze is a main loop that did not come round for eight seconds. Long loads can take that long too; then the end is noted,
// and the next start keeps nothing.
void *watch(void *) {
	unsigned last = 0;
	int still = 0;
	for (;;) {
		usleep(1000000);
		const unsigned now = beats;
		char line[96];
		still = now == last ? still + 1 : 0;
		last = now;
		if (!now || still != 8) continue;
		raw(line, snprintf(line, sizeof line, "FD_STALL no frame for 8 s after pass %u\n", now));
		stalled = 1;
		raw_record(300);
		stall_answered = 0;
		if (pthread_kill(main_thread, SIGUSR2) == 0) for (int i = 0; i < 100 && !stall_answered; ++i) usleep(10000);
		if (!stall_answered) raw(line, snprintf(line, sizeof line, "FD_STALL main thread did not answer\n"));
	}
	return nullptr;
}
void catch_faults() {
	static char stack[64 * 1024];
	stack_t alternate;
	memset(&alternate, 0, sizeof alternate);
	alternate.ss_sp = stack;
	alternate.ss_size = sizeof stack;
	sigaltstack(&alternate, nullptr);
	struct sigaction action;
	memset(&action, 0, sizeof action);
	action.sa_sigaction = on_fault;
	action.sa_flags = SA_SIGINFO | SA_ONSTACK;
	sigemptyset(&action.sa_mask);
	for (int signal : {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT, SIGSYS}) sigaction(signal, &action, nullptr);
	std::set_terminate(on_terminate);
	action.sa_sigaction = on_stall;
	action.sa_flags = SA_SIGINFO | SA_RESTART;
	sigaction(SIGUSR2, &action, nullptr);
	pthread_t watcher;
	if (pthread_create(&watcher, nullptr, watch, nullptr) == 0) pthread_detach(watcher);
}

std::string dated(const char *kind) {
	const time_t now = time(nullptr);
	char date[32] = "undated";
	if (const tm *local = localtime(&now)) strftime(date, sizeof date, "%Y%m%d-%H%M%S", local);
	return std::string(kind) + "-" + date + ".txt";
}
// The end of a file, at most `most` bytes.
void append(FILE *out, const char *title, const char *path, long most) {
	fprintf(out, "\n== %s\n", title);
	FILE *in = fopen(path, "rb");
	if (!in) { fprintf(out, "(none)\n"); return; }
	fseek(in, 0, SEEK_END);
	const long size = ftell(in);
	fseek(in, size > most ? size - most : 0, SEEK_SET);
	std::vector<char> block(65536);
	for (size_t n; (n = fread(block.data(), 1, block.size(), in)) > 0;) fwrite(block.data(), 1, n, out);
	fputc('\n', out);
	fclose(in);
}
void append_logs(FILE *out) {
	append(out, "GRAPHICS LOG", FD_DATA_PATH("/graphics.log"), 96 << 10);
	append(out, "AUDIO LOG", FD_DATA_PATH("/audio.log"), 16 << 10);
	append(out, "GAME LOG", FD_DATA_PATH("/debug.log"), 48 << 10);
	append(out, "START LOG", FD_DATA_PATH("/startup.log"), 4 << 10);
}
FILE *create(const std::string &name) {
	mkdir(FD_DATA_PATH("/reports"), 0777);
	return fopen((std::string(FD_DATA_PATH("/reports/")) + name).c_str(), "wb");
}
bool finish(FILE *out) { const bool ok = !ferror(out); return fclose(out) == 0 && ok; }

// What the last session left in crash.log, unless it was only a slow moment.
bool left_behind(std::string &text) {
	FILE *f = fopen(FD_DATA_PATH("/crash.log"), "rb");
	if (!f) return false;
	std::vector<char> block(65536);
	for (size_t n; text.size() < (1u << 20) && (n = fread(block.data(), 1, block.size(), f)) > 0;) text.append(block.data(), n);
	fclose(f);
	if (text.find("FD_CRASH") != std::string::npos || text.find("FD_TERMINATE") != std::string::npos) return true;
	const size_t stall = text.rfind("FD_STALL no frame");
	return stall != std::string::npos && text.find("FD_STALL over", stall) == std::string::npos;
}
const char *script_name(int i) { return i > 0 && i < MAX_SCRIPTS && rinfo[i] && rinfo[i]->name ? rinfo[i]->name : "-"; }
}

void problem_report_start() {
	std::string text;
	bool kept = true;
	if (left_behind(text)) {
		const std::string name = dated("crash");
		kept = false;
		if (FILE *out = create(name)) {
			fprintf(out, "FREEDINK PROBLEM REPORT 1\nkind=crash\n\n== CRASH\n%s", text.c_str());
			append_logs(out);
			kept = finish(out);
		}
		graphics_log("crash report of the last session: %s", kept ? name.c_str() : "could not be written");
	}
	// Not emptied when it could not be kept: the next start tries again.
	crash_file = open(FD_DATA_PATH("/crash.log"), O_WRONLY | O_CREAT | O_APPEND | (kept ? O_TRUNC : 0), 0666);
	char line[64];
	raw(line, snprintf(line, sizeof line, "FD_SESSION version=%s\n", FREEDINK_RELEASE));
	main_thread = pthread_self();
	stack_top = reinterpret_cast<uintptr_t>(__builtin_frame_address(0));
	catch_faults();
}

void problem_report_frame(bool paused) {
	static Uint64 last_pass = 0;
	static Uint32 last_line = 0, worst = 0, pressed = 0;
	const Uint64 ticks = SDL_GetPerformanceCounter();
	const Uint32 now = SDL_GetTicks();
	const Uint32 took = last_pass ? Uint32((ticks - last_pass) * 1000 / SDL_GetPerformanceFrequency()) : 0;
	last_pass = ticks;
	++beats;
	if (stalled) { char line[64]; stalled = 0; raw(line, snprintf(line, sizeof line, "FD_STALL over after %u ms\n", took)); }
	if (paused) { last_line = now; worst = pressed = 0; return; }
	pressed |= hd_physical_held | hd_physical_pressed; // a short press between two lines is kept
	if (took > worst) worst = took;
	if (now - last_line < 30) return;
	int sprites = 0;
	for (int i = 1; i <= last_sprite_created && i < MAX_SPRITES_AT_ONCE; ++i) sprites += spr[i].active;
	const sp &dink = spr[1];
	char flags[8];
	int n = 0;
	if (dink.freeze) flags[n++] = 'F';
	if (dink.nocontrol) flags[n++] = 'N';
	if (transition_in_progress) flags[n++] = 'T';
	if (game_choice.active) flags[n++] = 'C';
	if (screenlock) flags[n++] = 'L';
	if (wait4b.active) flags[n++] = 'W';
	if (!n) flags[n++] = '-';
	flags[n] = 0;
	const unsigned count = recorded;
	snprintf(record[count % LINES], LINE, "REC ms=%u dt=%u worst=%u pad=%05x go=%s%s%s%s. mode=%d map=%d at=%d,%d dir=%d seq=%d/%d pic=%d/%d brain=%d life=%d/%d f=%s n=%d say=%d\n",
		now, now - last_line, worst, pressed, sjoy.up ? "U" : "", sjoy.down ? "D" : "", sjoy.left ? "L" : "", sjoy.right ? "R" : "", mode, pplayer_map ? *pplayer_map : 0, dink.x, dink.y, dink.dir, dink.seq, dink.frame, dink.pseq, dink.pframe,
		dink.brain, plife ? *plife : 0, plifemax ? *plifemax : 0, flags, sprites, play.last_talk);
	recorded = count + 1;
	last_line = now;
	worst = pressed = 0;
}

std::string problem_report_write() {
	const std::string name = dated("report");
	FILE *out = create(name);
	if (!out) return {};
	graphics_log("problem report: %s", name.c_str());
	graphics_stats_flush();
	fprintf(out, "FREEDINK PROBLEM REPORT 1\nkind=player\nversion=%s\nms=%u\nquest=%s\nmap=%d\ncheats=%s,%s,%s,%s\nscripts=weapon:%d,magic:%d\n", FREEDINK_RELEASE,
		SDL_GetTicks(), paths_getdmodname() ? paths_getdmodname() : "-", pplayer_map ? *pplayer_map : 0, cheats().value(0), cheats().value(1), cheats().value(2), cheats().value(3), weapon_script, magic_script);
	fprintf(out, "\n== SPRITES\n");
	for (int i = 1; i <= last_sprite_created && i < MAX_SPRITES_AT_ONCE; ++i) if (spr[i].active) {
		const sp &s = spr[i];
		fprintf(out, "SPRITE %d at=%d,%d brain=%d seq=%d/%d pic=%d/%d size=%d hard=%d hp=%d editor=%d freeze=%d nodraw=%d move=%d script=%d:%s%s%.60s\n", i, s.x, s.y, s.brain,
			s.seq, s.frame, s.pseq, s.pframe, s.size, s.hard, s.hitpoints, s.sp_index, s.freeze, s.nodraw, s.move_active, s.script, script_name(s.script), s.brain == 8 ? " text=" : "", s.brain == 8 ? s.text : "");
	}
	fprintf(out, "\n== SCRIPTS\n");
	for (int i = 1; i < MAX_SCRIPTS; ++i) if (rinfo[i] && rinfo[i]->name)
		fprintf(out, "SCRIPT %d %s line=%d sprite=%d\n", i, rinfo[i]->name, rinfo[i]->debug_line, rinfo[i]->sprite);
	fprintf(out, "\n== VARIABLES\n");
	for (int i = 1; i < MAX_VARS; ++i) if (play.var[i].active)
		fprintf(out, "%s=%d scope=%d\n", play.var[i].name, play.var[i].var, play.var[i].scope);
	fprintf(out, "\n== ITEMS\n");
	for (int i = 0; i < NB_ITEMS; ++i) if (play.item[i].active) fprintf(out, "ITEM %d %.10s\n", i + 1, play.item[i].name);
	for (int i = 0; i < NB_MITEMS; ++i) if (play.mitem[i].active) fprintf(out, "MAGIC %d %.10s\n", i + 1, play.mitem[i].name);
	fprintf(out, "\n== LAST MINUTE\n");
	const unsigned count = recorded;
	for (unsigned i = count > LINES ? count - LINES : 0; i < count; ++i) fputs(record[i % LINES], out);
	append_logs(out);
	return finish(out) ? name : std::string();
}
#endif
