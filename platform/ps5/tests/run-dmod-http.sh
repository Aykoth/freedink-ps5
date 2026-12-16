#!/usr/bin/env bash
# Host-only libcurl policy test. --live fetches public catalog metadata only.
set -euo pipefail
cd "$(dirname "$0")/../../.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
if [[ -z ${DMOD_CURL_CFLAGS+x} ]]; then
    DMOD_CURL_CFLAGS=$(pkg-config --cflags libcurl)
fi
if [[ -z ${DMOD_CURL_LIBS+x} ]]; then
    DMOD_CURL_LIBS=$(pkg-config --libs libcurl)
fi
# Intentionally split compiler/linker flag lists from pkg-config.
"${CXX:-c++}" -std=c++11 -Wall -Wextra -Werror $DMOD_CURL_CFLAGS \
    platform/ps5/tests/test_dmod_http.cpp platform/ps5/online/dmod_http.cpp \
    platform/ps5/online/dmod_catalog.cpp $DMOD_CURL_LIBS -o "$out/test"
"$out/test" "${DMOD_CA_BUNDLE:-/etc/ssl/certs/ca-certificates.crt}" "$@"
