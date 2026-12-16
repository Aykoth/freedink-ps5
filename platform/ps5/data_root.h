// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef FREEDINK_PS5_DATA_ROOT_H
#define FREEDINK_PS5_DATA_ROOT_H
// Selected and validated by the native build. Preserve RC3 internal defaults
// for standalone host regression tests and the existing deployment layout.
#ifndef FREEDINK_DATA_ROOT
#define FREEDINK_DATA_ROOT "/data/freedink"
#endif
#define FD_DATA_PATH(suffix) FREEDINK_DATA_ROOT suffix
#endif
