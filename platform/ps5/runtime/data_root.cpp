// SPDX-License-Identifier: GPL-3.0-or-later
#include "../data_root.h"
#ifdef FREEDINK_FIND_STORAGE
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <pthread.h>
#include <sys/stat.h>
#include <unistd.h>
#ifndef FREEDINK_STORAGE_PREFIX
#define FREEDINK_STORAGE_PREFIX "" // tests put the drives inside a folder of their own
#endif
namespace {
const char *const roots[] = {
	FREEDINK_STORAGE_PREFIX "/data/freedink", FREEDINK_STORAGE_PREFIX "/mnt/ext1/freedink",
	FREEDINK_STORAGE_PREFIX "/mnt/usb0/freedink", FREEDINK_STORAGE_PREFIX "/mnt/usb1/freedink",
	FREEDINK_STORAGE_PREFIX "/mnt/usb2/freedink", FREEDINK_STORAGE_PREFIX "/mnt/usb3/freedink",
	FREEDINK_STORAGE_PREFIX "/mnt/usb4/freedink", FREEDINK_STORAGE_PREFIX "/mnt/usb5/freedink",
	FREEDINK_STORAGE_PREFIX "/mnt/usb6/freedink", FREEDINK_STORAGE_PREFIX "/mnt/usb7/freedink",
};
// The installed game, or an asset pack that first-time setup will install (or finish installing).
const char *const signs[] = { "/dink/map.dat", "/dink/dink.dat", "/dink/MAP.DAT", "/dink/DINK.DAT", "/dink/Map.dat", "/dink/Dink.dat", "/freedink-assets.zip" };

bool has_game(const char *root) {
	char path[256];
	for (unsigned i = 0; i < sizeof signs / sizeof *signs; ++i) {
		snprintf(path, sizeof path, "%s%s", root, signs[i]);
		const int fd = open(path, O_RDONLY | O_NONBLOCK);
		if (fd < 0) continue;
		struct stat st;
		const bool ok = fstat(fd, &st) == 0 && S_ISREG(st.st_mode) && st.st_size > 0;
		close(fd);
		if (ok) return true;
	}
	return false;
}

pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
const char *chosen;
bool found;
// A fixed table, so that the strings stay valid without using the heap. About 50 paths are in use.
enum { max_paths = 128, max_length = 192 };
char paths[max_paths][max_length];
int count;

// Call with the lock held.
void choose() {
	const char *root = nullptr;
	for (unsigned i = 0; i < sizeof roots / sizeof *roots && !root; ++i)
		if (has_game(roots[i])) root = roots[i];
	found = root != nullptr;
	const bool first = !chosen;
	chosen = found ? root : roots[0];
	if (first && !found) mkdir(chosen, 0777); // for the log, and for the player's files
}
}

extern "C" const char *fd_data_path(const char *suffix) {
	pthread_mutex_lock(&lock);
	if (!chosen) choose();
	char path[max_length];
	const int n = snprintf(path, sizeof path, "%s%s", chosen, suffix);
	const char *result = nullptr;
	for (int i = 0; i < count && !result; ++i)
		if (!strcmp(paths[i], path)) result = paths[i];
	if (!result) {
		if (count == max_paths || n < 0 || n >= max_length) {
			static const char message[] = "data_root: path table too small\n";
			(void)!write(2, message, sizeof message - 1);
			abort();
		}
		memcpy(paths[count], path, n + 1);
		result = paths[count++];
	}
	pthread_mutex_unlock(&lock);
	return result;
}

extern "C" bool fd_data_found(void) {
	pthread_mutex_lock(&lock);
	if (!chosen) choose();
	const bool result = found;
	pthread_mutex_unlock(&lock);
	return result;
}

extern "C" bool fd_data_retry(void) {
	pthread_mutex_lock(&lock);
	if (!found) choose();
	const bool result = found;
	pthread_mutex_unlock(&lock);
	return result;
}
#endif
