#include "../data_root.h"
// SPDX-License-Identifier: GPL-3.0-or-later
#include "hd_art.h"
#include "IOGfxSurfaceSW.h"
#include "editor_screen.h"
#include "graphics_stats.h"
#include "hd_resources.h"
#include "log.h"
#include "paths.h"
#include "SDL_ttf.h"
#include "SDL_image.h"
#include <cstdio>
#include <mutex>
#include <cstring>
#include <unordered_map>

extern TTF_Font *gfx_fonts_hd_dialog();
namespace {
struct Entry { Uint32 w, h, flags, length; Uint64 offset; int pack; };   // w, h: original size; flags 1: fully opaque, 2: JPEG strips
struct Loaded { SDL_Texture *texture; Uint64 used; size_t bytes; };
constexpr size_t MEMORY_LIMIT = size_t(768) << 20;
constexpr Uint32 MAX_SIDE = 1024, MAX_ENTRIES = 200000;
SDL_Renderer *renderer;
constexpr int PACKS = 3;        // 0 the main file; 1 the add-on's own, if any; 2 menus and full-screen pictures
FILE *packs[PACKS]; bool have_art;     // have_art: the main file or the menus' one is there
std::string pack_path[PACKS];
Uint64 frame;
std::unordered_map<Uint64, Entry> entries;
std::unordered_map<Uint64, Loaded> loaded;
size_t loaded_bytes, peak_bytes;
unsigned found, missing, loads, grounds; Uint64 load_ticks, ground_ticks[3], ground_worst;
bool wanted = true, settings_read, tried;      // who has the enhanced pictures wants to see them
unsigned ahead, prefetches; Uint64 prefetch_ticks, prefetch_worst;
SDL_Texture *ground_texture; SDL_Rect ground_src; bool ground_set;
Uint64 ground_keys[2][5]; bool ground_valid;

const char *settings_path() { return FD_DATA_PATH("/graphics-settings-v1.cfg"); }
const char *settings_temp() { return FD_DATA_PATH("/graphics-settings-v1.cfg.tmp"); }
void read_settings() {
    if (settings_read) return;
    settings_read = true;
    FILE *f = fopen(settings_path(), "rb");
    if (!f) return;
    unsigned char d[6] = {};
    if (fread(d, 1, 6, f) == 5 && !memcmp(d, "FDG1", 4) && d[4] <= 1) wanted = d[4] == 1;
    else log_error("Invalid graphics settings; using defaults");
    fclose(f);
}
Uint32 le32(const Uint8 *p) { return p[0] | p[1] << 8 | p[2] << 16 | Uint32(p[3]) << 24; }
Uint64 le64(const Uint8 *p) { return le32(p) | Uint64(le32(p + 4)) << 32; }

// Header "FDHDART1", scale, count; then count times: key, w, h, flags, length, offset; then the pictures (QOI chunks).
int read_pack(int pack, const std::string &path) {      // number of pictures, 0: no file, -1: damaged
    FILE *pak = fopen(path.c_str(), "rb");
    if (!pak) return 0;
    std::unordered_map<Uint64, Entry> entries;
    Uint8 head[16]; bool ok = fread(head, 1, 16, pak) == 16 && !memcmp(head, "FDHDART1", 8) && le32(head + 8) == HD_SCALE;
    Uint32 n = ok ? le32(head + 12) : 0;
    ok = ok && n && n <= MAX_ENTRIES;
    std::vector<Uint8> index(ok ? size_t(n) * 32 : 0);
    ok = ok && fread(index.data(), 1, index.size(), pak) == index.size() && fseek(pak, 0, SEEK_END) == 0;
    const Uint64 pak_size = ok ? Uint64(ftell(pak)) : 0;
    for (Uint32 i = 0; ok && i < n; i++) {
        const Uint8 *p = &index[size_t(i) * 32];
        Entry e = { le32(p + 8), le32(p + 12), le32(p + 16), le32(p + 20), le64(p + 24), pack };
        ok = e.w && e.h && e.w <= MAX_SIDE && e.h <= MAX_SIDE && e.offset <= pak_size && e.length <= pak_size - e.offset;
        entries[le64(p)] = e;
    }
    if (!ok) { log_error("%s is damaged and not used", path.c_str()); fclose(pak); return -1; }
    for (const auto &e : entries) ::entries[e.first] = e.second;
    packs[pack] = pak; pack_path[pack] = path;
    return int(n);
}
// The add-on's folder name, as its art file is called; empty in the campaign.
std::string quest_id() {
    const std::string dir = paths_getdmoddir() ? paths_getdmoddir() : "", root = FD_DATA_PATH("/dmods/");
    const std::string id = dir.compare(0, root.size(), root) ? "" : dir.substr(root.size());
    return id.find('/') == std::string::npos && id != "hdart" ? id : "";
}
bool open_pak() {
    if (tried) return have_art;
    tried = true;
    const int n = read_pack(0, FD_DATA_PATH("/hd/hdart.pak"));
    read_pack(2, FD_DATA_PATH("/hd/pictures.pak"));
    have_art = packs[0] || packs[2];
    if (!have_art) return false;
    const std::string id = quest_id();
    const int own = id.empty() ? 0 : read_pack(1, std::string(FD_DATA_PATH("/hd/")) + id + ".pak");
    graphics_log("hd art: %d pictures, %d of the add-on %s", n, own, id.c_str());
    return true;
}
void close_paks() {
    for (FILE *&f : packs) { if (f) fclose(f); f = nullptr; }
    have_art = false; entries.clear(); tried = false;
}
// QOI byte stream (qoiformat.org), RGBA, without its header. Fails on short or bad input instead of guessing.
bool decode(const Uint8 *s, size_t n, Uint8 *out, size_t pixels) {
    Uint8 seen[64][4] = {}, c[4] = {0, 0, 0, 255}; size_t p = 0; int run = 0;
    for (size_t i = 0; i < pixels; i++, out += 4) {
        if (run) run--;
        else {
            if (p >= n) return false;
            const Uint8 b = s[p++];
            if (b == 0xfe || b == 0xff) { const size_t k = b == 0xfe ? 3 : 4; if (n - p < k) return false; memcpy(c, s + p, k); p += k; }
            else if (b >> 6 == 0) memcpy(c, seen[b], 4);
            else if (b >> 6 == 1) { c[0] += ((b >> 4) & 3) - 2; c[1] += ((b >> 2) & 3) - 2; c[2] += (b & 3) - 2; }
            else if (b >> 6 == 2) { if (p >= n) return false; const int g = (b & 63) - 32, x = s[p++]; c[0] += g - 8 + (x >> 4); c[1] += g; c[2] += g - 8 + (x & 15); }
            else run = b & 63;
            memcpy(seen[(c[0] * 3 + c[1] * 5 + c[2] * 7 + c[3] * 11) & 63], c, 4);
        }
        memcpy(out, c, 4);
    }
    return true;
}
// Large blocks are kept and used again: giving 15 MB back to the PS5 costs the game about 0.13 s.
constexpr size_t SMALL_BLOCK = 128 << 10, KEEP_LIMIT = size_t(384) << 20;
std::mutex blocks_lock; std::vector<std::vector<Uint8>> blocks; size_t blocks_bytes;
void take(std::vector<Uint8> &v, size_t n) {
    if (v.capacity() < n && n >= SMALL_BLOCK) {
        std::lock_guard<std::mutex> hold(blocks_lock);
        size_t best = blocks.size();
        for (size_t i = 0; i < blocks.size(); i++) if (blocks[i].capacity() >= n && blocks[i].capacity() / 4 <= n
            && (best == blocks.size() || blocks[i].capacity() < blocks[best].capacity())) best = i;
        if (best < blocks.size()) {
            v.swap(blocks[best]); blocks_bytes -= v.capacity();
            std::swap(blocks[best], blocks.back()); blocks.pop_back();
        }
    }
    v.resize(n);
}
void give(std::vector<Uint8> &v) {
    if (v.capacity() >= SMALL_BLOCK) {
        std::lock_guard<std::mutex> hold(blocks_lock);
        if (blocks_bytes + v.capacity() <= KEEP_LIMIT) { blocks_bytes += v.capacity(); blocks.push_back(std::move(v)); v = {}; return; }
    }
    std::vector<Uint8>().swap(v);
}
bool read_raw(const Entry &e, std::vector<Uint8> &raw, FILE **from) {
    FILE *f = from[e.pack];
    take(raw, e.length);
    return f && fseek(f, long(e.offset), SEEK_SET) == 0 && fread(raw.data(), 1, raw.size(), f) == raw.size();
}
struct Strip { const Uint8 *data; size_t length; Uint8 *out; int w, h; bool ok; };
int unpack_strip(void *arg) {
    Strip &p = *static_cast<Strip *>(arg);
    SDL_Surface *s = IMG_LoadJPG_RW(SDL_RWFromConstMem(p.data, int(p.length)));
    p.ok = s && s->w == p.w && s->h == p.h
        && SDL_ConvertPixels(p.w, p.h, s->format->format, s->pixels, s->pitch, SDL_PIXELFORMAT_RGBA32, p.out, p.w * 4) == 0;
    SDL_FreeSurface(s);
    return 0;
}
// No renderer and no file access: also runs on the background thread.
bool unpack(const Entry &e, const std::vector<Uint8> &raw, std::vector<Uint8> &px) {
    const int w = e.w * HD_SCALE, h = e.h * HD_SCALE;
    take(px, size_t(w) * h * 4);
    if (!(e.flags & 2)) return decode(raw.data(), raw.size(), px.data(), px.size() / 4);
    // Number of strips, their lengths, then the strips from top to bottom, all of the same height. One thread each.
    const size_t n = raw.size() >= 4 ? le32(raw.data()) : 0;
    if (!n || n > 16 || h % n || raw.size() < 4 + n * 4) return false;
    std::vector<Strip> strips(n); size_t at = 4 + n * 4; bool ok = true;
    for (size_t i = 0; i < n; i++) {
        const size_t length = le32(&raw[4 + i * 4]);
        if (length > raw.size() - at) return false;
        strips[i] = {raw.data() + at, length, &px[i * (h / n) * w * 4], w, int(h / n), false}; at += length;
    }
    std::vector<SDL_Thread *> threads(n, nullptr);
    for (size_t i = 1; i < n; i++) threads[i] = SDL_CreateThread(unpack_strip, "hd strip", &strips[i]);
    for (size_t i = 0; i < n; i++) if (threads[i]) SDL_WaitThread(threads[i], nullptr); else unpack_strip(&strips[i]);
    for (const Strip &p : strips) ok = ok && p.ok;
    return ok;
}
// Read and unpacked beside the game, one after another: the other pictures of a screen with water or fire, then the
// ground of the screens around it.
struct Job {
    Uint64 key; Entry entry; bool later;     // later: for another screen, so nothing waits for it
    std::vector<Uint8> raw, px; bool ok; SDL_atomic_t done;
    Job(Uint64 k, const Entry &e, bool l) : key(k), entry(e), later(l), ok(false) { SDL_AtomicSet(&done, 0); }
    ~Job() { give(raw); give(px); }
};
size_t job_bytes(const Entry &e) { return size_t(e.w) * e.h * HD_SCALE * HD_SCALE * 4; }
constexpr size_t AHEAD_LIMIT = size_t(256) << 20;
std::vector<Job *> jobs, before; SDL_Thread *worker; SDL_atomic_t cancel;
int work(void *) {
    FILE *f[PACKS] = {};                                     // the game reads through its own
    for (int i = 0; i < PACKS; i++) if (packs[i]) f[i] = fopen(pack_path[i].c_str(), "rb");
    for (Job *j : jobs) {
        if (SDL_AtomicGet(&cancel)) break;
        if (SDL_AtomicGet(&j->done)) continue;
        j->ok = read_raw(j->entry, j->raw, f) && unpack(j->entry, j->raw, j->px);
        give(j->raw);
        SDL_AtomicSet(&j->done, 1);
    }
    for (FILE *g : f) if (g) fclose(g);
    return 0;
}
void drop(std::vector<Job *> &list) { GraphicsTimer timer(STEP_FREE); for (Job *j : list) delete j; list.clear(); }
// Stops after the picture in hand; keeps the finished ones.
void stop_worker() {
    GraphicsTimer timer(STEP_WAIT);
    SDL_AtomicSet(&cancel, 1);
    if (worker) SDL_WaitThread(worker, nullptr);
    worker = nullptr; SDL_AtomicSet(&cancel, 0);
    std::vector<Job *> finished;
    for (Job *j : jobs) if (SDL_AtomicGet(&j->done) && j->ok) finished.push_back(j); else delete j;
    jobs.swap(finished);
}
void end_jobs() { stop_worker(); drop(jobs); drop(before); }
SDL_Texture *load(const Entry &e, const std::vector<Uint8> *ready = nullptr) {
    GraphicsTimer timer(STEP_LOAD);
    const Uint64 start = SDL_GetPerformanceCounter();
    std::vector<Uint8> raw, own; Uint64 read_done = start;
    if (!ready) {
        const bool got = read_raw(e, raw, packs); read_done = SDL_GetPerformanceCounter();
        if (!got || !unpack(e, raw, own)) { log_error("hdart.pak: unreadable picture"); return nullptr; }
        give(raw); ready = &own;
    }
    const std::vector<Uint8> &px = *ready; const Uint64 unpacked = SDL_GetPerformanceCounter();
    SDL_Texture *t = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, e.w * HD_SCALE, e.h * HD_SCALE);
    if (t && SDL_UpdateTexture(t, nullptr, px.data(), e.w * HD_SCALE * 4) < 0) { SDL_DestroyTexture(t); t = nullptr; }
    if (!t) { graphics_stats_error(SDL_GetError()); return nullptr; }
    give(own);
    SDL_SetTextureScaleMode(t, SDL_ScaleModeLinear);
    const Uint64 end = SDL_GetPerformanceCounter();
    loads++; load_ticks += end - start;
    if (e.flags & 2) {
        grounds++; ground_ticks[0] += read_done - start; ground_ticks[1] += unpacked - read_done; ground_ticks[2] += end - unpacked;
        ground_worst = SDL_max(ground_worst, end - start);
    }
    return t;
}
}

bool hd_enhanced_wanted() { read_settings(); return wanted && open_pak(); }
bool hd_enhanced_available() { return open_pak(); }
bool hd_enhanced_set(bool on) {
    read_settings(); wanted = on;
    const unsigned char d[] = {'F', 'D', 'G', '1', (unsigned char)on};
    FILE *f = fopen(settings_temp(), "wb");
    if (!f) return false;
    bool ok = fwrite(d, 1, 5, f) == 5;
    if (fclose(f) != 0) ok = false;
    if (ok && rename(settings_temp(), settings_path()) == 0) return true;
    remove(settings_temp());
    return false;
}
void hd_art_start(SDL_Renderer *r) { renderer = r; }
static void report() {
    const double ms = 1000.0 / SDL_GetPerformanceFrequency(), n = grounds ? grounds : 1;
    graphics_log("hd art: found=%u missing=%u loads=%u load_ms=%.0f peak_mb=%.0f grounds=%u ahead=%u read/unpack/upload_ms=%.1f/%.1f/%.1f worst=%.1f screens=%u ms=%.1f worst=%.1f",
        found, missing, loads, ms * load_ticks, peak_bytes / 1048576.0, grounds, ahead, ms * ground_ticks[0] / n,
        ms * ground_ticks[1] / n, ms * ground_ticks[2] / n, ms * ground_worst,
        prefetches, ms * prefetch_ticks / (prefetches ? prefetches : 1), ms * prefetch_worst);
}
static void menu_stop();
void hd_art_stop() {
    end_jobs(); menu_stop();
    if (loads) report();
    for (auto &l : loaded) SDL_DestroyTexture(l.second.texture);
    loaded.clear(); loaded_bytes = 0; ground_set = false; renderer = nullptr;
    close_paks();
    blocks.clear(); blocks_bytes = 0;
}
void hd_art_quest() {
    end_jobs(); ground_set = ground_valid = false;
    for (auto &l : loaded) if (renderer) SDL_DestroyTexture(l.second.texture);
    loaded.clear(); loaded_bytes = 0;
    close_paks();
}
extern int truecolor;
bool hd_art_on() { return renderer && truecolor && hd_enhanced_wanted(); }
SDL_Renderer *hd_art_renderer() { return renderer; }
void hd_art_frame() {
    frame++;
    if (frame % 3600 == 0 && loads) report();
    while (loaded_bytes > MEMORY_LIMIT) {
        auto oldest = loaded.end();
        for (auto i = loaded.begin(); i != loaded.end(); ++i)
            if (oldest == loaded.end() || i->second.used < oldest->second.used) oldest = i;
        if (oldest == loaded.end() || oldest->second.used + 2 > frame) break;   // still on screen
        SDL_DestroyTexture(oldest->second.texture); loaded_bytes -= oldest->second.bytes; loaded.erase(oldest);
    }
}
Uint64 hd_hash(const void *data, size_t n, Uint64 h) {
    const Uint8 *p = static_cast<const Uint8 *>(data);
    while (n--) { h ^= *p++; h *= 1099511628211ull; }
    return h;
}
Uint64 hd_sprite_key(const void *file, size_t n, int transparent) {
    const Uint8 t = Uint8(transparent); return hd_hash(&t, 1, hd_hash(file, n));
}
static std::unordered_map<Uint64, Loaded>::iterator keep(Uint64 key, const Entry &e, SDL_Texture *t) {
    const size_t bytes = size_t(e.w) * e.h * HD_SCALE * HD_SCALE * 4;
    loaded_bytes += bytes; if (loaded_bytes > peak_bytes) peak_bytes = loaded_bytes;
    return loaded.insert({key, {t, frame, bytes}}).first;
}
bool hd_art_get(Uint64 key, int w, int h, HdPicture *out) {
    auto e = key && have_art ? entries.find(key) : entries.end();
    if (e == entries.end() || int(e->second.w) != w || int(e->second.h) != h) return false;
    auto l = loaded.find(key);
    if (l == loaded.end()) {
        const std::vector<Uint8> *ready = nullptr;
        for (Job *j : jobs) if (j->key == key) {
            const bool done = SDL_AtomicGet(&j->done);
            if (!done && !j->later) return false;
            if (done && j->ok) ready = &j->px;
        }
        SDL_Texture *t = load(e->second, ready);
        if (!t) { entries.erase(e); return false; }
        l = keep(key, e->second, t);
    }
    l->second.used = frame; *out = {l->second.texture, (e->second.flags & 1) != 0};
    return true;
}

static Uint64 ground_key(IOGfxSurface **tiles, const editor_screen_tilerefs *refs, int water, int fire) {
    Uint64 h = 14695981039346656037ull;
    for (int i = 0; i < 96; i++) {
        int t = refs[i].square_full_idx0; const int set = t / 128;
        if (set == 7) t += water * 128; else if (set == 18) t += fire * 128;
        auto *s = t >= 0 && t / 128 < 41 ? dynamic_cast<IOGfxSurfaceSW *>(tiles[t / 128 + 1]) : nullptr;
        const Uint64 pair[2] = { s ? s->art : 0, Uint64(t % 128) };
        h = hd_hash(pair, sizeof pair, h);
    }
    return h;
}
static void add_job(Uint64 k, bool later) {
    auto e = entries.find(k);
    if (e == entries.end()) return;
    auto l = loaded.find(k);
    if (l != loaded.end()) { l->second.used = frame; return; }
    for (const Job *j : jobs) if (j->key == k) return;
    for (size_t i = 0; i < before.size(); i++) if (before[i]->key == k) {
        jobs.push_back(before[i]); before.erase(before.begin() + i); jobs.back()->later = later; return;
    }
    if (later) {
        size_t bytes = job_bytes(e->second);
        for (const Job *j : jobs) bytes += job_bytes(j->entry);
        if (bytes > AHEAD_LIMIT) return;
    }
    jobs.push_back(new Job(k, e->second, later));
}
void hd_ground_near(IOGfxSurface **tiles, const editor_screen_tilerefs *refs) {
    if (hd_art_on() && !worker) add_job(ground_key(tiles, refs, 0, 0), true);
}
void hd_art_near(const std::vector<HdWanted> &wanted) {
    if (hd_art_on() && !worker) for (const HdWanted &w : wanted) if (w.key) add_job(w.key, true);
}
void hd_ground_start() {
    drop(before);
    if (!worker && !jobs.empty() && hd_art_on()) worker = SDL_CreateThread(work, "hd ground", nullptr);
    if (!worker) drop(jobs);      // loaded when first shown instead
}
void hd_ground_begin(IOGfxSurface **tiles, const editor_screen_tilerefs *refs) {
    ground_set = ground_valid = false;
    stop_worker(); drop(before);
    if (!hd_art_on()) { drop(jobs); return; }
    for (int water = 0; water < 2; water++) for (int fire = 0; fire < 5; fire++)
        ground_keys[water][fire] = ground_key(tiles, refs, water, fire);
    for (const Job *j : jobs) if (j->key == ground_keys[0][0] && !loaded.count(j->key)) ahead++;
    HdPicture p; ground_valid = hd_art_get(ground_keys[0][0], 600, 400, &p);
    if (ground_valid) found++; else missing++;
    before.swap(jobs);
    if (!ground_valid) return;
    for (int i = 1; i < 10; i++) {
        if (i / 5 && i % 5) continue;    // only one of the two moves at a time
        if (ground_keys[i / 5][i % 5] != ground_keys[0][0]) add_job(ground_keys[i / 5][i % 5], false);
    }
}
void hd_ground_tile(int water, int fire, int cell) {
    ground_set = false; HdPicture p;
    if (!ground_valid || !hd_art_on() || (!hd_art_get(ground_keys[water][fire], 600, 400, &p)
        && !hd_art_get(ground_keys[0][0], 600, 400, &p))) return;      // not ready yet: it stands still a moment longer
    ground_texture = p.texture; ground_set = true;
    ground_src = {cell % 12 * 50 * HD_SCALE, cell / 12 * 50 * HD_SCALE, 50 * HD_SCALE, 50 * HD_SCALE};
}
bool hd_ground_take(SDL_Texture **t, SDL_Rect *src) {
    if (!ground_set) return false;
    ground_set = false; *t = ground_texture; *src = ground_src; return true;
}

bool hd_art_ready(Uint64 key) {
    auto l = loaded.find(key);
    if (l != loaded.end()) l->second.used = frame;
    return l != loaded.end() || !entries.count(key);
}
bool hd_art_busy(Uint64 key) {
    if (worker) for (Job *j : jobs) if (j->key == key) return !SDL_AtomicGet(&j->done);
    return false;
}
bool hd_ground_side(IOGfxSurface **tiles, const editor_screen_tilerefs *refs, HdPicture *out) {
    return hd_art_on() && hd_art_get(ground_key(tiles, refs, 0, 0), 600, 400, out);
}
bool hd_ground_side_busy(IOGfxSurface **tiles, const editor_screen_tilerefs *refs) { return hd_art_busy(ground_key(tiles, refs, 0, 0)); }
void hd_ground_cell(const HdPicture &ground, int cell) {
    ground_texture = ground.texture; ground_set = true;
    ground_src = {cell % 12 * 50 * HD_SCALE, cell / 12 * 50 * HD_SCALE, 50 * HD_SCALE, 50 * HD_SCALE};
}

struct Batch { std::vector<Job *> jobs; SDL_atomic_t next; };
static int work_batch(void *arg) {
    Batch &b = *static_cast<Batch *>(arg);
    for (;;) {
        const int i = SDL_AtomicAdd(&b.next, 1);
        if (i >= int(b.jobs.size())) return 0;
        b.jobs[i]->ok = unpack(b.jobs[i]->entry, b.jobs[i]->raw, b.jobs[i]->px);
    }
}
void hd_art_prefetch(const std::vector<HdWanted> &wanted) {
    if (!hd_art_on()) return;
    const Uint64 start = SDL_GetPerformanceCounter();
    Batch b; SDL_AtomicSet(&b.next, 0);
    for (const HdWanted &w : wanted) {
        auto e = w.key ? entries.find(w.key) : entries.end();
        if (e == entries.end() || int(e->second.w) != w.w || int(e->second.h) != w.h) continue;
        auto l = loaded.find(w.key);
        if (l != loaded.end()) { l->second.used = frame; continue; }
        bool twice = false;
        for (const Job *j : b.jobs) twice = twice || j->key == w.key;
        if (twice) continue;
        auto r = before.begin();
        while (r != before.end() && (*r)->key != w.key) ++r;
        if (r != before.end()) {       // unpacked while the player was on the screen before
            SDL_Texture *t = load(e->second, &(*r)->px);
            if (t) { keep(w.key, e->second, t); delete *r; before.erase(r); continue; }
        }
        GraphicsTimer timer(STEP_READ);
        Job *j = new Job(w.key, e->second, false);
        if (read_raw(j->entry, j->raw, packs)) b.jobs.push_back(j); else delete j;
    }
    if (b.jobs.empty()) return;
    std::vector<SDL_Thread *> threads;
    for (size_t i = 1; i < 6 && i < b.jobs.size(); i++) threads.push_back(SDL_CreateThread(work_batch, "hd art", &b));
    work_batch(&b);
    for (SDL_Thread *t : threads) if (t) SDL_WaitThread(t, nullptr);
    for (Job *j : b.jobs) {
        SDL_Texture *t = j->ok ? load(j->entry, &j->px) : nullptr;
        if (t) keep(j->key, j->entry, t);
        delete j;
    }
    const Uint64 took = SDL_GetPerformanceCounter() - start;
    prefetches++; prefetch_ticks += took; prefetch_worst = SDL_max(prefetch_worst, took);
}

// The same words at HD_SCALE times the font size, squeezed into the place the original letters take.
SDL_Texture *hd_text_texture(const std::vector<HdTextLine> &lines, int w, int h) {
    TTF_Font *font = gfx_fonts_hd_dialog();
    if (!font || !renderer || w <= 0 || h <= 0) return nullptr;
    SDL_Surface *all = SDL_CreateRGBSurfaceWithFormat(0, w * HD_SCALE, h * HD_SCALE, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!all) return nullptr;
    bool ok = true;
    for (const HdTextLine &l : lines) {
        SDL_Surface *s = TTF_RenderUTF8_Blended(font, l.text.c_str(), l.color);
        if (!s) { ok = false; break; }
        SDL_Rect at = {l.at.x * HD_SCALE, l.at.y * HD_SCALE, l.at.w * HD_SCALE, l.at.h * HD_SCALE};
        SDL_Surface *fit = s;
        if (abs(s->w - at.w) > HD_SCALE || abs(s->h - at.h) > HD_SCALE) {
            fit = SDL_CreateRGBSurfaceWithFormat(0, at.w, at.h, 32, SDL_PIXELFORMAT_ARGB8888);
            if (fit) { SDL_SetSurfaceBlendMode(s, SDL_BLENDMODE_NONE); SDL_SoftStretchLinear(s, nullptr, fit, nullptr); SDL_FreeSurface(s); }
        }
        if (!fit) { ok = false; break; }
        SDL_SetSurfaceBlendMode(fit, SDL_BLENDMODE_BLEND);
        SDL_Rect clip = {0, 0, l.src.w * HD_SCALE, fit->h};
        SDL_BlitSurface(fit, &clip, all, &at); SDL_FreeSurface(fit);
    }
    SDL_Texture *t = ok ? SDL_CreateTextureFromSurface(renderer, all) : nullptr;
    SDL_FreeSurface(all);
    if (t) SDL_SetTextureScaleMode(t, SDL_ScaleModeLinear);
    return t;
}

namespace {
struct MenuStep { SDL_Surface *picture; SDL_Rect src; SDL_FRect dst; SDL_Color color; };
struct MenuPicture { SDL_Texture *texture; Uint64 key; };
std::vector<MenuStep> menu;
std::unordered_map<SDL_Surface *, MenuPicture> menu_pictures;
std::unordered_map<const hd::Font *, const hd::Font *> menu_fonts;
std::vector<MenuStep> backdrop;
SDL_Surface *menu_frame; int menu_x, menu_y;

// Clear pixels take the colour of their neighbours, or smooth enlarging gives every edge a dark line.
SDL_Texture *menu_texture(SDL_Surface *s) {
    SDL_Surface *c = SDL_ConvertSurfaceFormat(s, SDL_PIXELFORMAT_RGBA32, 0);
    if (!c) return nullptr;
    const Uint8 *in = static_cast<const Uint8 *>(s->pixels); Uint8 *out = static_cast<Uint8 *>(c->pixels);
    if (s->format->format == SDL_PIXELFORMAT_RGBA32) for (int y = 0; y < c->h; y++) for (int x = 0; x < c->w; x++) {
        if (in[y * s->pitch + x * 4 + 3]) continue;
        int n = 0, sum[3] = {};
        for (int v = SDL_max(y - 1, 0); v <= SDL_min(y + 1, c->h - 1); v++) for (int u = SDL_max(x - 1, 0); u <= SDL_min(x + 1, c->w - 1); u++) {
            const Uint8 *p = in + v * s->pitch + u * 4;
            if (p[3]) { n++; for (int k = 0; k < 3; k++) sum[k] += p[k]; }
        }
        if (n) for (int k = 0; k < 3; k++) out[y * c->pitch + x * 4 + k] = Uint8(sum[k] / n);
    }
    SDL_Texture *t = SDL_CreateTextureFromSurface(renderer, c);
    if (t) SDL_SetTextureScaleMode(t, SDL_ScaleModeLinear);
    SDL_FreeSurface(c);
    return t;
}
// The larger picture of the art file, if there is one; m.src then means a part of that.
SDL_Texture *menu_picture(MenuStep &m) {
    auto p = menu_pictures.find(m.picture);
    if (p == menu_pictures.end()) {
        const Uint64 key = hd_hash(m.picture->pixels, size_t(m.picture->pitch) * m.picture->h);
        p = menu_pictures.emplace(m.picture, MenuPicture{menu_texture(m.picture), key}).first;
    }
    HdPicture large;
    if (!hd_art_on() || !hd_art_get(p->second.key, m.picture->w, m.picture->h, &large)) return p->second.texture;
    m.src = {m.src.x * HD_SCALE, m.src.y * HD_SCALE, m.src.w * HD_SCALE, m.src.h * HD_SCALE};
    return large.texture;
}
void menu_note(SDL_Surface *src, const SDL_Rect *s, SDL_FRect d) {
    SDL_Color c = {255, 255, 255, 255};
    SDL_GetSurfaceColorMod(src, &c.r, &c.g, &c.b);
    menu.push_back({src, s ? *s : SDL_Rect{0, 0, src->w, src->h}, {d.x + menu_x, d.y + menu_y, d.w, d.h}, c});
}
void menu_letter(const hd::Font &font, unsigned c, SDL_Surface *target, int pen, int y) {
    if (target != menu_frame || !hd_art_on()) return;
    auto twice = menu_fonts.find(&font);
    const hd::Font &f = twice == menu_fonts.end() ? font : *twice->second;
    const float k = twice == menu_fonts.end() ? 1 : 0.5f; const hd::Glyph &g = f.glyph[c];
    if (&f != &font) { Uint8 r, gr, b; SDL_GetSurfaceColorMod(font.atlas, &r, &gr, &b); SDL_SetSurfaceColorMod(f.atlas, r, gr, b); }
    menu_note(f.atlas, &g.source, {pen + g.dx * k, y + g.dy * k, g.source.w * k, g.source.h * k});
}
}
static void menu_stop() {
    for (auto &p : menu_pictures) if (p.second.texture) SDL_DestroyTexture(p.second.texture);
    menu_pictures.clear(); menu.clear(); backdrop.clear();
}
void hd_menu_begin(SDL_Surface *frame, int x, int y) {
    menu.clear(); menu_frame = frame; menu_x = x; menu_y = y; hd::letter_drawn = menu_letter;
}
void hd_menu_font(const hd::Font &font, const hd::Font &twice) { if (twice.atlas) menu_fonts[&font] = &twice; }
int hd_menu_blit(SDL_Surface *src, const SDL_Rect *s, SDL_Surface *dst, SDL_Rect *d) {
    if (dst == menu_frame && hd_art_on())
        menu_note(src, s, {d ? float(d->x) : 0, d ? float(d->y) : 0, float(s ? s->w : src->w), float(s ? s->h : src->h)});
    return SDL_BlitSurface(src, s, dst, d);
}
int hd_menu_scaled(SDL_Surface *src, const SDL_Rect *s, SDL_Surface *dst, SDL_Rect *d) {
    if (dst == menu_frame && hd_art_on())
        menu_note(src, s, d ? SDL_FRect{float(d->x), float(d->y), float(d->w), float(d->h)} : SDL_FRect{0, 0, float(dst->w), float(dst->h)});
    return SDL_BlitScaled(src, s, dst, d);
}
int hd_menu_fill(SDL_Surface *dst, const SDL_Rect *d, Uint32 color) {
    if (dst == menu_frame && hd_art_on()) {
        SDL_Color c; SDL_GetRGB(color, dst->format, &c.r, &c.g, &c.b); c.a = 255;
        const SDL_Rect r = d ? *d : SDL_Rect{0, 0, dst->w, dst->h};
        menu.push_back({nullptr, {}, {float(r.x + menu_x), float(r.y + menu_y), float(r.w), float(r.h)}, c});
    }
    return SDL_FillRect(dst, d, color);
}
bool hd_menu_show(SDL_Texture *screen) {
    if (menu.empty() || !renderer || !screen) return false;
    bool ok = SDL_SetRenderTarget(renderer, screen) == 0;
    for (MenuStep &m : menu) {
        const SDL_FRect d = {m.dst.x * HD_SCALE, m.dst.y * HD_SCALE, m.dst.w * HD_SCALE, m.dst.h * HD_SCALE};
        if (!m.picture) {
            SDL_SetRenderDrawColor(renderer, m.color.r, m.color.g, m.color.b, 255);
            ok = SDL_RenderFillRectF(renderer, &d) == 0 && ok;
            continue;
        }
        SDL_Texture *t = menu_picture(m);
        if (!t) { ok = false; continue; }
        SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
        SDL_SetTextureColorMod(t, m.color.r, m.color.g, m.color.b);
        ok = SDL_RenderCopyF(renderer, t, &m.src, &d) == 0 && ok;
        SDL_SetTextureColorMod(t, 255, 255, 255);
    }
    menu.clear();
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_SetRenderTarget(renderer, nullptr);
    if (!ok) graphics_stats_error(SDL_GetError());
    return true;
}
void hd_menu_backdrop(SDL_Surface *src, const SDL_Rect &at) {
    if (at.x == 0 && at.y == 0) backdrop.clear();     // the first picture of a new title screen
    backdrop.push_back({src, {0, 0, src->w, src->h}, {float(at.x), float(at.y), float(at.w), float(at.h)}, {}});
}
static Uint64 picture_sides;
void hd_picture_named(Uint64 key) { picture_sides = key ? hd_hash("sides", 5, key) : 0; }
bool hd_picture_sides(const SDL_Rect &middle, int bar, int light) {
    HdPicture p;
    if (bar <= 0 || !hd_art_on() || !hd_art_get(picture_sides, 2 * bar, 480, &p)) return false;
    const float f = middle.h / 480.f; const Uint8 c = Uint8(SDL_clamp(light, 0, 255));
    SDL_SetTextureBlendMode(p.texture, SDL_BLENDMODE_NONE); SDL_SetTextureColorMod(p.texture, c, c, c);
    for (int right = 0; right < 2; right++) {
        const SDL_Rect s = {right * bar * HD_SCALE, 0, bar * HD_SCALE, 480 * HD_SCALE};
        const SDL_FRect d = {right ? float(middle.x + middle.w) : middle.x - bar * f, float(middle.y), bar * f, float(middle.h)};
        if (SDL_RenderCopyF(renderer, p.texture, &s, &d) < 0) graphics_stats_error(SDL_GetError());
    }
    SDL_SetTextureColorMod(p.texture, 255, 255, 255);
    return true;
}
bool hd_menu_sides(const SDL_Rect &middle, int bar, int light) {
    const float f = middle.h / 480.f; const Uint8 c = Uint8(SDL_clamp(light, 0, 255));
    if (bar > 0) for (MenuStep &m : backdrop) {
        SDL_Texture *t = menu_picture(m);
        if (!t) continue;
        SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND); SDL_SetTextureColorMod(t, c, c, c);
        const int part = int(bar / m.dst.w * m.src.w);
        for (int right = 0; right < 2; right++) {
            const SDL_Rect s = {right ? m.src.x + m.src.w - part : m.src.x, m.src.y, part, m.src.h};
            const SDL_FRect d = {right ? float(middle.x + middle.w) : middle.x - bar * f, middle.y + m.dst.y * f, bar * f, m.dst.h * f};
            if (SDL_RenderCopyExF(renderer, t, &s, &d, 0, nullptr, SDL_FLIP_HORIZONTAL) < 0) graphics_stats_error(SDL_GetError());
        }
        SDL_SetTextureColorMod(t, 255, 255, 255);
    }
    const bool drawn = bar > 0 && !backdrop.empty();
    backdrop.clear();
    return drawn;
}
