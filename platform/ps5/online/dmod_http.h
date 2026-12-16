// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dmod_catalog.h"
#include <atomic>
#include <cstdio>
namespace dmod {
// Intended for a single background worker, not the render thread.
// Initialize one session before starting work, and join the worker before
// destroying it. Native linking/CA provisioning is a separate milestone.
struct TransferProgress {
    std::atomic<bool> cancelled{false};
    std::atomic<std::uint64_t> received{0};
    std::atomic<std::uint64_t> total{0};
};
class HttpSession {
public:
    explicit HttpSession(const std::string &ca_bundle);
    ~HttpSession();
    HttpSession(const HttpSession&)=delete;
    HttpSession& operator=(const HttpSession&)=delete;
    bool catalog(std::vector<CatalogEntry>&out, TransferProgress&progress,std::string&error);
    // Caller owns a newly created private staging file and must discard it
    // on failure; no installation or archive extraction occurs here.
    bool download(const CatalogEntry&entry, std::FILE *stage,
                  TransferProgress&progress,std::string&error);
private:
    std::string ca_;
    bool initialized_;
};
}
