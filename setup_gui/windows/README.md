# RC3 online Setup for Windows

Run the online installer on 64-bit Windows with WSL 2 enabled and the [Microsoft Visual C++ x64 runtime](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist/) installed. Keep the EXE in a writable local folder with room for the builder, downloads and game output. Use separate paths for Setup, your source assets and the generated application.

## First build

1. Select your campaign and artwork in Setup. Automatic FTP starts unchecked.
2. On Build, Setup downloads [Ubuntu Base 26.04.1 AMD64](https://cdimage.ubuntu.com/ubuntu-base/releases/26.04/release/ubuntu-base-26.04.1-base-amd64.tar.gz) over HTTPS. The expected size is 34,931,253 bytes. The expected SHA-256 is `a496a960472ce474a59590b8987d3a1135d3cbef1991f3b1abe8cacfea8bf85a`. This digest was checked against the Ubuntu CD Image Automatic Signing Key and its signed checksum list.
3. Setup verifies the download and imports a dedicated WSL 2 distribution named `FreeDink-PS5-RC3-Online`. Its storage and cached image live in `freedink-rc3-online` next to the executable. Leave the builder folder in place.
4. APT installs prerequisites inside this distribution using Ubuntu's signed repositories. The worker verifies the toolchain downloads separately. Plan for several hundred MB of network traffic beyond the initial image. The package repository contents may change over time.
5. Later builds reuse the registered distribution and cached dependencies. A pre-existing distribution with an unexpected marker or an occupied, unregistered destination stops setup. Setup never unregisters another distribution.

## Recovery

If a download times out, check connectivity and run Build again. Setup keeps verified downloads. If a cached Ubuntu Base file fails its hash check, remove only the indicated damaged archive and retry. Keep the builder data and your campaign intact. When reporting a failure, remove personal paths, addresses and credentials from the log.

See [rebuild instructions](../../docs/QT-REBUILD.md). The online packaging script uses `setup_gui/release/windows_download.py` as its Windows worker. The original spec and `setup_gui/windows_worker.py` describe the earlier bundled-image build. The [historical audit](ROOTFS.md) is retained for traceability.

Select the full HD installation to enable HD interface and D-Mod features. Choose the target storage and directory or FFPKG format independently. FFPKG generation uses bundled UFS2Tool and the official Microsoft .NET 10 runtime; the dedicated Ubuntu builder installs ICU automatically.
