// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef FREEDINK_PS5_DATA_ROOT_H
#define FREEDINK_PS5_DATA_ROOT_H
#ifdef FREEDINK_FIND_STORAGE
// One program for every drive. The first folder with game files is used: internal, then M.2, then USB.
// It is chosen at the first use and then stays, except that fd_data_retry() may still find one while none was found.
// Returned strings are never freed or changed, but do not keep them in static data: the choice may not be final yet.
extern "C" const char *fd_data_path(const char *suffix); // suffix: "" or "/..."
// True when the chosen folder held game files or an asset pack when it was chosen.
extern "C" bool fd_data_found(void);
// Looks again if nothing was found so far (a USB drive can appear late). Returns fd_data_found().
extern "C" bool fd_data_retry(void);
#define FD_DATA_PATH(suffix) fd_data_path(suffix)
#define FREEDINK_DATA_ROOT fd_data_path("")
#else
// Fixed folder, set by the build. Preserve RC3 internal defaults
// for standalone host regression tests and the existing deployment layout.
#ifndef FREEDINK_DATA_ROOT
#define FREEDINK_DATA_ROOT "/data/freedink"
#endif
#define FD_DATA_PATH(suffix) FREEDINK_DATA_ROOT suffix
#endif
#endif
