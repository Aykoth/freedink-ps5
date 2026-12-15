# Architecture

Upstream baseline: gitGNU/gnu_freedink commit 5629418f6ce9bb0cc5f556d4f19a6754b61453ae. CMake option FREEDINK_NATIVE_PS5 selects replacement translation units under platform/ps5/engine and runtime support under platform/ps5/runtime. The native startup code, linker layout and converter integrate with the reference clean-room runtime. SDL2 supplies graphics, input and audio. The original engine and asset formats remain intact.

Allocator: small allocations switch to an expandable mmap-backed pool after native heap failure; regions are 64 MiB with a 512 MiB ceiling. Large allocations use direct mappings. This avoids repeated native heap failures. The port retains native allocation fallback and ownership-aware free/realloc. Save I/O uses buffered little-endian serialization and temporary-file replacement. Ghostknight corrections cover DinkC argument types and soundbank return indexing. The audio engine retains SDL_mixer/TiMidity and original formats.
