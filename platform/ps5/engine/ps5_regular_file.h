// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <sys/stat.h>

// Native fstat on the tested PS5 filesystem returns st_nlink=0 even for
// ordinary regular files with a valid mode and size. Treat this as unknown,
// not as proof of a single link. Only permit it in managed read-only paths
// and atomic-replacement save operations; never write such an inode in place.
inline bool ps5_regular_file(const struct stat &info,bool allow_unknown_links) {
    if(!S_ISREG(info.st_mode))return false;
    if(info.st_nlink==1)return true;
#ifdef FREEDINK_PS5
    return allow_unknown_links&&info.st_nlink==0;
#else
    (void)allow_unknown_links;
    return false;
#endif
}
