# RC2 builder rootfs provenance

Recovered from the tested rootfs APT history, not a newly tested reproduction.

Base: Ubuntu Base 26.04.1 AMD64 (`ubuntu-base-26.04.1-base-amd64.tar.gz`), SHA-256 `a496a960472ce474a59590b8987d3a1135d3cbef1991f3b1abe8cacfea8bf85a`.

APT suites: resolute, resolute-updates, resolute-backports, resolute-security. The original installation transaction on 2026-12-15 was:

```sh
apt-get install -y --no-install-recommends ca-certificates python3 python3-pil cmake make ninja-build pkg-config git wget unzip xz-utils gcc g++ libstdc++6 libffi8 libedit2 zlib1g libzstd1 libxml2-16 libtinfo6 libbsd0 libmd0
```

The resulting image contains `/etc/freedink-builder-image` with value `freedink-ps5-rc2-v1`. The tested gzip archive SHA-256 is `b108e952b18d11364d44ba9d6c5f6dded2878ea2dc295abbf7c0e0e464407e14`.

The final package inventory contains 217 records. Recreating the image requires exact package versions, archived repositories or equivalent verified package artifacts, and confirmation of export/cleanup steps. The command above alone is not a reproducible build or a corresponding-source offer. Do not export an existing personal WSL environment for public distribution.

## Historical source index audit

The signed Ubuntu snapshot source indexes for `20261215T220000Z` (release, updates and security) contain 126 of the 129 exact source/version pairs. See `rootfs-source-index-audit.json`. Index membership does not establish that every source archive is downloadable. Three older versions (base-files 14ubuntu6.2, libgcrypt20 1.12.0-2ubuntu1, pam 1.7.0-5ubuntu3.1) require an earlier snapshot or alternative archive. Binary publication remains pending.

Follow-up: all three missing exact versions have been located via their `.dsc` descriptors in the `20260901T120000Z` snapshot. The audit JSON now records the applicable snapshot per package. All 129 versions are identified; complete archive download and checksum verification remain outstanding. Ubuntu documents an intended snapshot retention of at least two years (https://snapshot.ubuntu.com/); long-term source availability must therefore be addressed separately.
