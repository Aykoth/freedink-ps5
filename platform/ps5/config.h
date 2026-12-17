#ifndef CONFIG_H
#define CONFIG_H

#define PACKAGE "freedink"
#define PACKAGE_NAME "GNU FreeDink"
#define VERSION "109.6"
#define PACKAGE_STRING "GNU FreeDink 109.6"
#define PACKAGE_BUGREPORT "bug-freedink@gnu.org"
#include "data_root.h"
#define LOCALEDIR FD_DATA_PATH("/locale")
#define BUILD_DATA_DIR FREEDINK_DATA_ROOT

#define HAVE_UNISTD_H 1
#define HAVE_STDLIB_H 1
#define HAVE_STRING_H 1
#define HAVE_STRINGS_H 1
#define HAVE_SYS_STAT_H 1
#define HAVE_SYS_TYPES_H 1
#define HAVE_DIRENT_H 1
#define HAVE_ERRNO_H 1
#define HAVE_LOCALE_H 1
#define HAVE_ALLOCA_H 1
#define HAVE_VASPRINTF 1
#define HAVE_STRCASECMP 1

#define SDL_HINT_ANDROID_SEPARATE_MOUSE_AND_TOUCH "SDL_ANDROID_SEPARATE_MOUSE_AND_TOUCH"
#endif
