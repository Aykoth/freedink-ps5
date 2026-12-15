#ifndef _PS5_PROGNAME_H
#define _PS5_PROGNAME_H

static const char *program_name = "freedink";
static inline void set_program_name(const char *argv0) {
    if (argv0 && *argv0) program_name = argv0;
}

#endif
