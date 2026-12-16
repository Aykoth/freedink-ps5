#include "../data_root.h"
/*
 * ps5-native-app-boilerplate - Native application startup.
 * Copyright (C) 2026 BlackBearReloaded
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Initializes the platform runtime, runs static constructors and main, and
 * hands normal process termination back to the platform runtime.
 */

#include <cstddef>
#include <cstdint>
#include <fcntl.h>
#include <unistd.h>
extern "C" void fd_checkpoint(const char *s) { unsigned n=0; while(s[n]) ++n; (void)write(2,s,n); int fd=open(FD_DATA_PATH("/startup.log"),O_WRONLY|O_CREAT|O_APPEND,0666); if(fd>=0){ (void)write(fd,s,n); (void)close(fd); } }

using Destructor = void (*)();
using Initializer = void (*)();

extern "C"
{
    void _init_env(void *process_parameters);
    int atexit(Destructor callback);
    [[noreturn]] void exit(int status);
    int sceSystemServiceLoadExec(const char *path, const char **arguments);
    int application_main(int argc, char **argv, char **envp) __asm__("main");

    extern Initializer __preinit_array_start[] __attribute__((weak));
    extern Initializer __preinit_array_end[] __attribute__((weak));
    extern Initializer __init_array_start[] __attribute__((weak));
    extern Initializer __init_array_end[] __attribute__((weak));
    extern Initializer __fini_array_start[] __attribute__((weak));
    extern Initializer __fini_array_end[] __attribute__((weak));
}

namespace
{
void run_forward(Initializer *first, Initializer *last) noexcept
{
    if (first == nullptr || last == nullptr)
        return;
    while (first != last)
        { fd_checkpoint("constructor before\n"); (*first++)(); fd_checkpoint("constructor after\n"); }
}

void run_reverse(Initializer *first, Initializer *last) noexcept
{
    if (first == nullptr || last == nullptr)
        return;
    while (last != first)
        (*--last)();
}
} // namespace

extern "C" __attribute__((weak)) void catchReturnFromMain(int status)
{
    (void)status;
}

extern "C" void _init()
{
    run_forward(__preinit_array_start, __preinit_array_end);
    run_forward(__init_array_start, __init_array_end);
}

extern "C" void _fini()
{
    run_reverse(__fini_array_start, __fini_array_end);
}

extern "C" [[noreturn]] __attribute__((visibility("default"))) void
_start(void *process_parameters, Destructor loader_teardown)
{

    const int argc = *static_cast<const int *>(process_parameters);
    auto *parameters = static_cast<std::uint8_t *>(process_parameters);
    auto **argv = reinterpret_cast<char **>(parameters + sizeof(std::uint64_t));


    _init_env(process_parameters);
    fd_checkpoint("03 after init_env\n");
    fd_checkpoint("FreeDink data root: " FREEDINK_DATA_ROOT "\n");
    if (loader_teardown != nullptr)
        (void)atexit(loader_teardown);
    (void)atexit(_fini);
    fd_checkpoint("04 before init\n");
    _init();
    fd_checkpoint("05 before main\n");
#ifdef FREEDINK_HEART_TRACE
    fd_checkpoint("HEART diagnostic build active\n");
#endif
    const int status = application_main(argc, argv, nullptr);
    fd_checkpoint("06 main returned\n");
    catchReturnFromMain(status);
    // Native titles must ask the shell to close them after application cleanup.
    fd_checkpoint("07 requesting native shell exit\n");
    (void)sceSystemServiceLoadExec("exit", nullptr);
    // A successful request may return before the shell finishes closing us.
    // Do not enter the known-faulting libc exit path.
    fd_checkpoint("08 shell exit request returned; waiting for closure\n");
    for (;;) sleep(1);
}
