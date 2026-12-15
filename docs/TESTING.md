# Testing

RC1 initial console regression: all nine user checks passed (startup, new game, sprites, movement/transitions, collision, audio, wizard encounter, inventory/controller, save/load). Clean CMake compiled 78 objects without diagnostic object reuse; converted and signed executable passed inspection. Recorded RC1 SHA-256: 19944aefe62264e1f1a0dd3d7d42ff1d9d57c1ad4bd573ea05bea2d872ee5a71. Runtime checkpoint: one native heap failure, 876623 pool hits, 81 successful sound effect starts, 98 successful audio loads, no matching fatal kernel errors in captured interval. MIDI intro 5–7 ms, gameplay 23–146 ms. These are observations, not universal benchmarks.

For each new build test the same nine checks, then longer sessions and multiple saves. Inspect startup.log, debug.log, audio.log and memory-performance.log under /data/freedink. Keep logs local and redact paths or personal data before sharing. Verify fresh builds separately; a successful short regression does not certify the entire campaign.

A fresh local Git checkout on the prepared Ubuntu host reproduced the console-tested RC1 executable byte-for-byte (SHA-256 above). No root config.h or diagnostic object files were required. This does not yet establish fresh-host SDK reproducibility.
