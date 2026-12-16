# RC2 Windows packaging reference

The adjacent Windows entry point, worker, requirements lock and PyInstaller spec are recovered from the tested RC2-HD build. The spec preserves the original Windows staging paths, not a new standalone build recipe.

From a checkout containing the frozen commit, create the embedded source with `git archive --format=tar.gz e4cb88b > rc2-e4cb88b.tar.gz`. Expected SHA-256: `5456eb39c7197baa91f5cbda815239852a12a8c36d8dc3090255c60547e9801c`.

The tested staging layout contains `windows-rc2-hd-e4cb88b/setup_gui/` (frozen source plus the recovered Windows launcher, worker and GUI), `rootfs-cache/freedink-rc2-rootfs.tar.gz`, `rootfs-cache/rootfs.sha256`, and the source archive above. Run the spec from the staging root using the locked Windows Python environment. The rootfs creation recipe and redistribution review remain pending; do not publish the binary yet.
