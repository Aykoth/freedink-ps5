// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace dmod {
constexpr std::size_t max_catalog_bytes = 4 * 1024 * 1024;
constexpr std::size_t max_catalog_entries = 4096;
constexpr std::uint64_t max_download_bytes = 512ULL * 1024 * 1024;
constexpr const char *catalog_url = "https://www.dinknetwork.com/api";
struct CatalogEntry {
    std::string title, url, author, description, version, updated;
    std::uint64_t bytes = 0; // 0: size unknown
    unsigned rating_tenths = 0;
    bool rated = false;
};
enum class Sort { Title, Newest, Rating };
// Accept only the Dink Network's download namespace over HTTPS. The
// catalogue currently advertises legacy HTTP URLs; normalize just those.
bool download_url(const std::string &input, std::string &https_url);
// Parse a complete response transactionally: preserve previous cache on error.
bool parse_catalog(const std::string &response, std::vector<CatalogEntry> &out,
                   std::string &error);
std::vector<std::size_t> filter_catalog(const std::vector<CatalogEntry> &entries,
                                        const std::string &query, Sort sort);
}
