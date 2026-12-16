# Native PS5 platform

- `engine/`: PS5-specific engine overrides.
- `runtime/`: startup, memory, asset extraction and linker support.
- `patches/`: patches to pinned external reference tooling.
- `tests/`: targeted regression tests.

Build and package orchestration is separate in [packaging/ps5](../../packaging/ps5). See [Architecture](../../docs/ARCHITECTURE.md) for details.
