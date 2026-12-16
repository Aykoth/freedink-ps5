# Historical RC2 bundled builder

Recovered from the tested rootfs APT history, not a newly tested reproduction.

Base: Ubuntu Base 26.04.1 AMD64 (`ubuntu-base-26.04.1-base-amd64.tar.gz`), SHA-256 `a496a960472ce474a59590b8987d3a1135d3cbef1991f3b1abe8cacfea8bf85a`.

APT suites: resolute, resolute-updates, resolute-backports, resolute-security. The original installation transaction on 2026-12-15 was:

```sh
apt-get install -y --no-install-recommends ca-certificates python3 python3-pil cmake make ninja-build pkg-config git wget unzip xz-utils gcc g++ libstdc++6 libffi8 libedit2 zlib1g libzstd1 libxml2-16 libtinfo6 libbsd0 libmd0
```

The resulting image contains `/etc/freedink-builder-image` with value `freedink-ps5-rc2-v1`. The tested gzip archive SHA-256 is `b108e952b18d11364d44ba9d6c5f6dded2878ea2dc295abbf7c0e0e464407e14`.

The final package inventory contains 217 records. Recreating the image requires exact package versions, archived repositories or equivalent verified package artifacts, and confirmation of export/cleanup steps. The command above alone is not a reproducible build or a corresponding-source offer. Do not export an existing personal WSL environment for public distribution.

## Historical source index audit

The online candidate obtains Ubuntu Base from Canonical at first use. This record concerns the earlier bundled filesystem.

The signed source indexes for snapshot `20261215T220000Z` cover 126 source/version pairs. The signed indexes for `20260901T120000Z` cover the three older versions of base-files, libgcrypt20 and pam. The audit checked all 129 descriptors and 285 referenced archives against the signed index hashes, sizes and descriptor records. A local source TAR uses canonical filenames and contains 414 regular files. Its SHA-256 is `32419b99138082db4b4b4a1f0409320b80a94f7f22164781a1935e829c372556`.
