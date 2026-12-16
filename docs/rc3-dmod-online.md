# RC3 online D-Mod management

## Verified foundation (2026-12-16)

- The public Dink Network endpoint at https://www.dinknetwork.com/api
  returns pipe-delimited catalog metadata. A GET was sufficient; no
  impersonation, user account or authentication is required. The observed
  response contained 396 entries (87,496 bytes), with title, download link,
  author, size in decimal MB, rating (including missing ratings), description,
  version, update date and thumbnail fields. The response itself is not
  committed or redistributed.
- The HD engine was used as a behavioral reference only; the implementation
  here is independent. All observed package links were ordinary HTTP URLs
  under dinknetwork.com/download/. The client upgrades these to HTTPS and
  will not fall back to plaintext. A public HTTPS HEAD request confirmed
  one package endpoint supports HTTPS and advertises the expected byte size.
- Native C++11 catalog parser and libcurl transport are under
  platform/ps5/online; they are deliberately not linked into the playable
  RC3 build yet. Host testing retrieved and parsed the live response with
  certificate and hostname verification enabled. The sources compile into
  PS5 SDK objects; this does not demonstrate native networking or launch
  compatibility. No D-Mod content was downloaded in this check.
- The parser bounds response size and record count, validates URLs, rejects
  duplicate packages/invalid rows without changing the previous catalog,
  handles unrated entries, sanitizes bitmap-font strings and supports title,
  date, rating and title/author filtering.
- The transport permits only HTTPS, uses an explicit trusted CA file,
  rejects redirects and unexpected response codes, caps transfers and
  checks known byte counts. It supports cancellation and progress with
  atomic counters; a caller must supply a new private staging file.
  No external package can be installed by the transport alone. Size checks
  are not publisher signatures or authenticated content hashes.
- A native libarchive preflight scanner additionally reads every tar/bzip2
  payload, bounds decoded sizes and entry counts, rejects unsafe/colliding
  paths, links and incomplete/ambiguous game roots, and produces a filtered
  extraction plan without writing files. The initial native scanner accepts
  ASCII path components of at most 120 bytes; broader filename support is
  pending. Seventeen generated archive fixtures passed and the scanner
  cross-compiled with the PS5 SDK.
- The local Python importer validates tar archives and folders, excludes
  save state, rejects links/traversal/collisions/oversize data, refuses
  replacement, stages before publishing and records SHA-256 file manifests.
  Synthetic regression cases and a private temporary import of the
  user's existing Mystery Island copy passed; no mod files were added
  to the repository.

## Before an in-game hardware build

1. Audit PS5 libcurl/libarchive dependency imports, license notices,
   source availability and certificate provisioning. The SDK presently
   contains both libraries. No insecure TLS mode is permitted.
2. Use the native archive preflight plan to implement bounded extraction,
   managed manifests and transactional installation. Protect the campaign,
   runtime configuration, existing D-Mod installations and all saves.
   Validate cancellation, insufficient space, malformed archives and
   interrupted downloads. Stage and verify before publishing.
3. Add controller-friendly D-Mods navigation in the title UI, with
   installed/browse views, sorting, package details, explicit confirmation,
   progress, offline/error states, refresh and safe cancellation. Keep
   existing New/Load/Continue/Quit order.
4. Implement safe campaign switching and return-to-selector lifecycle.
   Verify independent save namespaces on PS5. Do not use process
   termination as the normal switch mechanism; Quit remains a separate
   RC3 release task.
5. Run native build/launch and real hardware regression. Verify current
   automatic deployment availability before any new executable transfer.
   No automatic update or overwrite of existing mods in the first version.

## Tests

Host parser: `platform/ps5/tests/run-dmod-catalog.sh`.
Host HTTPS policy: `platform/ps5/tests/run-dmod-http.sh` (libcurl development
headers and library; `--live` fetches catalog metadata). For a system
without pkg-config metadata, set DMOD_CURL_CFLAGS and DMOD_CURL_LIBS.
Use DMOD_CA_BUNDLE for a different trusted CA bundle.
Host archive preflight: `platform/ps5/tests/run-dmod-archive.sh`
(libarchive development headers/library; fixtures are synthetic).
Set DMOD_ARCHIVE_CFLAGS and DMOD_ARCHIVE_LIBS if pkg-config metadata is absent.
Local installer: `python3 -B -m unittest discover -s setup_gui/tests`.

Game assets, personal artwork and D-Mod packages remain user-provided or
downloaded directly by the user from the original host. The catalog
availability, mod compatibility and network behavior remain unvalidated
on physical PS5.

## First physical D-Mod test build (2026-12-16)

Enable `FREEDINK_DMOD_SELECTOR=ON FREEDINK_HD_INTERFACE=ON` for the
experimental native build. It discovers managed D-Mod manifests using the
native directory enumeration API and validates nonempty core game files.
When an installed D-Mod is present, the launch-time selector offers the
original campaign and installed D-Mods before game-specific data and
scripts are initialized. Existing remapped gameplay buttons are unaffected;
physical Cross confirms and Circle returns to the original campaign.
No full engine restart or online transfer is linked into this build.

Mystery Island v1.01 was staged from the player's existing local 1.08
installation and verified on their console (178 game files plus manifest).
The original base campaign and saves were not replaced; the managed save
scope is dmod-saves/installed/island. The build signed and the console's
decrypted ELF was verified against the converted executable; hardware
launch, gameplay and save isolation are pending user confirmation.

The launch selector is deliberately a preliminary test path: to choose a
different campaign, close and relaunch FreeDink. Native online browsing,
transactional package extraction and a return-to-selector lifecycle still
require implementation and hardware verification.
