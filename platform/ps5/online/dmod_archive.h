// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>
#include "dmod_store.h"
namespace dmod {
struct ArchiveFile {
    std::string path; // relative to the selected game root
    std::uint64_t bytes;
};
enum class ArchivePhase { Verifying, Extracting, Publishing };
struct ArchiveProgress {
    std::atomic<ArchivePhase> phase{ArchivePhase::Verifying};
    std::atomic<std::uint64_t> bytes{0}, total{0};
};
struct ArchivePlan {
    std::string wrapper; // empty for a flat tar
    std::vector<ArchiveFile> files;
    std::uint64_t bytes=0;
};
// Inspect the complete private bzip2/tar download before any installation.
// Reject unsafe paths and ambiguous roots; no filesystem writes here.
// The caller retains ownership of the archive stream, positioned at start.
bool inspect_archive(std::FILE *source,const std::atomic<bool>&cancelled,
                     ArchivePlan &out,std::string &error,ArchiveProgress *progress=nullptr);
// Install a traditional D-Mod archive (optionally wrapped in a single-entry ZIP).
// Extract the verified stream into an exclusive private directory and publish
// only after complete extraction and a compatible SHA-256 manifest.
bool install_archive(std::FILE *source,const std::string &data_root,
                     const std::string &title,const std::atomic<bool>&cancelled,
                     Installed &out,std::string &error,ArchiveProgress *progress=nullptr,
                     const std::string &version={},bool local=false);
}
