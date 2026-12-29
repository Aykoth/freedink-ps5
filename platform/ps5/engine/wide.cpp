// SPDX-License-Identifier: GPL-3.0-or-later
#ifdef HAVE_CONFIG_H
#include <config.h>
#endif
#if defined(FREEDINK_ACCELERATED) && defined(FREEDINK_HD_INTERFACE)
#include "wide.h"
#include "../data_root.h"
#include "IOGfxSurfaceSW.h"
#include "IOGfxDisplay.h"
#include "DMod.h"
#include "dinkini.h"
#include "freedink.h"
#include "game_state.h"
#include "editor_screen.h"
#include "game_engine.h"
#include "gfx.h"
#include "gfx_sprites.h"
#include "gfx_tiles.h"
#include "graphics_stats.h"
#include "live_screen.h"
#include "live_sprite.h"
#include "live_sprites_manager.h"
#include "log.h"
#include "rect.h"
#include "status.h"
#include "text.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

namespace {
const char *settings_path() { return FD_DATA_PATH("/screen-settings-v1.cfg"); }
const char *settings_temp() { return FD_DATA_PATH("/screen-settings-v1.cfg.tmp"); }
int shape = SHAPE_SCENERY; bool settings_read;

enum State { NONE, LOADING, READY };
struct Side {
    std::unique_ptr<IOGfxSurfaceSW> base;  // the whole neighbouring screen, placed as if it were the current one
    int map = 0; State state = NONE;
    editor_screen scr; bool prepared = false;
    bool hidden[100] = {};     // things of the current screen not to be drawn here
    int cell[3][8]; bool own = false;                      // no screen there: the current one goes on, mirrored
    std::vector<int> seqs; size_t next = 0; std::vector<HdWanted> art;
    float shown = 0; Uint64 asked = 0;
};
Side now[2], old[2], kept;                 // kept: the screen just left, as it was
std::unique_ptr<IOGfxSurfaceSW> strip[2], panel[2], beside[2];   // beside: the stone beside a full-screen picture
std::vector<std::unique_ptr<IOGfxSurfaceSW>> spare;
Uint64 panel_from = 0; bool covered, picture, scrolling, any_screen; Uint32 last_tick;

unsigned sides_made; double sides_ms, sides_worst;    // from entering a screen to the side being drawn
void report() {
    if (sides_made) graphics_log("wide: sides=%u ready_ms=%.1f worst=%.1f", sides_made, sides_ms / sides_made, sides_worst);
}

// What the player last saw on a screen, for this session.
struct Seen { bool known; int vision; bool gone[101]; };
Seen seen[769]; int live_map;      // the screen the live things stand on: a script sets the new number before it is loaded

std::unique_ptr<IOGfxSurfaceSW> buffer(int w, int h) {
    return std::unique_ptr<IOGfxSurfaceSW>(static_cast<IOGfxSurfaceSW *>(g_display->allocBuffer(w, h)));
}
std::unique_ptr<IOGfxSurfaceSW> big() {
    if (spare.empty()) return buffer(640, 480);
    auto b = std::move(spare.back()); spare.pop_back(); return b;
}
void clear(Side &s) {
    if (s.base) spare.push_back(std::move(s.base));
    s.base.reset(); s.map = 0; s.state = NONE; s.prepared = s.own = false; s.shown = 0; memset(s.hidden, 0, sizeof s.hidden); s.seqs.clear(); s.art.clear(); s.next = 0;
}
void move(Side &to, Side &from) { clear(to); std::swap(to, from); }

// Things that stand still. People and animals are left out: they start somewhere else when the screen is entered.
bool scenery(int brain) { return brain == 0 || brain == 6; }

int neighbour(int side) {
    if (wide_shape() != SHAPE_SCENERY) return 0;
    const int here = *pplayer_map, to = here + (side ? 1 : -1);
    if (here < 1 || here > 768 || to < 1 || to > 768 || (here - 1) / 32 != (to - 1) / 32) return 0;
    if (g_dmod.map.loc[to] <= 0 || (g_dmod.map.indoor[to] != 0) != (g_dmod.map.indoor[here] != 0)) return 0;
    return to;
}

bool elsewhere;      // looking at another screen than the player's: what was gone there when it was left stays gone
// Runs f with the game looking at another screen. Its own state is put back afterwards.
template <class F> void as_screen(Side &s, F f) {
    static editor_screen mine;
    const int map = *pplayer_map, vision = *pvision;
    mine = cur_ed_screen; cur_ed_screen = s.scr; *pplayer_map = s.map; if (!s.own) *pvision = seen[s.map].known ? seen[s.map].vision : 0;
    if (!s.prepared) { update_play_changes(); s.scr = cur_ed_screen; s.prepared = true; }
    elsewhere = !s.own; f(); elsewhere = false;
    cur_ed_screen = mine; *pplayer_map = map; *pvision = vision;
}
bool shows(int j) {
    const editor_sprite &e = cur_ed_screen.sprite[j];
    if (e.active != 1 || (e.vision != 0 && e.vision != *pvision)) return false;
    if (e.type == 0) return true;
    const Seen &was = seen[*pplayer_map];
    return e.type == 1 && scenery(e.brain) && !(elsewhere && was.known && was.gone[j]);
}
void put_editor_sprite(int j, int dx, int inside = 0) {
    const editor_sprite &e = cur_ed_screen.sprite[j];
    const int h = add_sprite_dumb(e.x + dx, e.y, 0, e.seq, e.frame, e.size);
    if (h <= 0) return;
    spr[h].alt = e.alt;
    // A mirrored thing that reaches into the picture would be cut off there: left out.
    rect box, real;
    if (!inside || (get_box(h, &box, &real, true) && (inside > 0 ? box.left >= 20 : box.right <= 620))) draw_sprite_game(IOGFX_background, h);
    lsm_remove_sprite(h);
}

// Where a thing of the current screen is drawn.
bool box_of(int j, rect *box) {
    const editor_sprite &e = cur_ed_screen.sprite[j];
    check_seq_status(e.seq);       // the side may be drawn before the screen itself
    const int h = add_sprite_dumb(e.x, e.y, 0, e.seq, e.frame, e.size);
    rect real;
    if (h <= 0) return false;
    spr[h].alt = e.alt;
    const bool ok = get_box(h, box, &real, true);
    lsm_remove_sprite(h);
    return ok;
}
// Things made to stand in a row (tree tops above a wood) end where the screen ends: the width of one, else 0.
int row_width(int j, int side) {
    rect box;
    return box_of(j, &box) && abs(side ? box.right - 620 : box.left - 20) <= 8 && box.right - box.left >= 100 ? box.right - box.left : 0;
}
// Maps carry a thing that stands across the edge on both screens. Drawn twice its shadow is too dark, so for each thing
// of the neighbour: which one of the current screen it is (0: none).
// Some screens hold a thing twice on one spot: -1 for what is not to be drawn at all.
// Hidden: copies that lie all but outside the current screen, which never showed them, beside the neighbour's own.
void twins(const editor_screen &other, int side, int of[100], bool hidden[100]) {
    struct Pair { int far, mine, theirs; };
    std::vector<Pair> pairs; bool taken[100] = {}, spare[100] = {};
    std::fill(of, of + 100, 0);
    for (int j = 1; j <= 99; j++) {
        const editor_sprite &a = cur_ed_screen.sprite[j]; rect box;
        if (!shows(j) || !box_of(j, &box) || (side ? box.right <= 620 : box.left >= 20)) continue;
        for (int k = 1; k <= 99; k++) {
            const editor_sprite &b = other.sprite[k];
            if (b.active != 1 || b.type > 1 || b.seq != a.seq || b.frame != a.frame || b.size != a.size || memcmp(&b.alt, &a.alt, sizeof a.alt)) continue;
            const int dx = abs(b.x + (side ? 600 : -600) - a.x), dy = abs(b.y - a.y);
            spare[j] |= dx <= 40 && dy <= 40 && (side ? 620 - box.left : box.right - 20) <= 24;
            if (dx <= 24 && dy <= 24) pairs.push_back({dx + dy, j, k});
        }
    }
    std::sort(pairs.begin(), pairs.end(), [](const Pair &a, const Pair &b) { return a.far < b.far; });
    for (const Pair &p : pairs) if (!taken[p.mine] && !of[p.theirs]) { taken[p.mine] = true; of[p.theirs] = p.mine; }
    for (const Pair &p : pairs) if (p.far <= 2 && !of[p.theirs]) of[p.theirs] = -1;
    for (int j = 1; j <= 99; j++) hidden[j] = spare[j] && !taken[j];
}
// The screen just left is kept as a picture, with its own things only: not enough if something here reaches into it.
bool reaches(int side) {
    for (int j = 1; j <= 99; j++) {
        rect box;
        if (shows(j) && box_of(j, &box) && (side ? box.right > 620 : box.left < 20)) return true;
    }
    return false;
}

// The ground along one edge of a screen: 40 mean colours from top to bottom.
void ground_edge(const editor_screen_tilerefs *refs, bool right, int out[40][3]) {
    static SDL_Surface *column;
    if (!column) column = SDL_CreateRGBSurfaceWithFormat(0, 8, 400, 32, SDL_PIXELFORMAT_RGB888);
    memset(out, 0, 40 * sizeof *out);
    if (!column) return;
    SDL_FillRect(column, NULL, 0);
    for (int y = 0; y < 8; y++) {
        const int t = refs[y * 12 + (right ? 11 : 0)].square_full_idx0;
        auto *set = t >= 0 && t / 128 < 41 ? dynamic_cast<IOGfxSurfaceSW *>(g_dmod.bgTilesets.slots[t / 128 + 1]) : nullptr;
        if (!set) continue;
        SDL_Rect src = {t % 128 % 12 * 50 + (right ? 42 : 0), t % 128 / 12 * 50, 8, 50}, dst = {0, y * 50, 8, 50};
        SDL_BlitSurface(set->image, &src, column, &dst);
    }
    for (int y = 0; y < 400; y++) {
        const Uint32 *p = reinterpret_cast<const Uint32 *>(static_cast<const Uint8 *>(column->pixels) + y * column->pitch);
        for (int x = 0; x < 8; x++) for (int c = 0; c < 3; c++) out[y / 10][c] += p[x] >> (16 - 8 * c) & 255;
    }
    for (int i = 0; i < 40; i++) for (int c = 0; c < 3; c++) out[i][c] /= 80;
}
// Many maps keep unrelated places side by side: a cave next to a house, the sea next to a wood. The ground of such
// pairs does not meet. In the campaign connected pairs differ along at most half of the edge, others from 0.62 on.
// Outdoors a wood may begin exactly at the edge (campaign 600/601): there the same set of ground pictures is enough.
bool connected(const editor_screen &other, int side, bool outdoor) {
    int mine[40][3], theirs[40][3], differ = 0, seen_ground = 0;
    ground_edge(cur_ed_screen.t, side, mine); ground_edge(other.t, !side, theirs);
    for (int i = 0; i < 40; i++) {
        int d = 0, a = 0, b = 0;
        for (int c = 0; c < 3; c++) { d += abs(mine[i][c] - theirs[i][c]); a += mine[i][c]; b += theirs[i][c]; }
        differ += d > 60; seen_ground += a > 40 && b > 40;
    }
    if (seen_ground == 0) return false;
    if (differ * 100 <= 40 * 56) return true;
    for (int y = 0; outdoor && y < 8; y++)
        if (cur_ed_screen.t[y * 12 + (side ? 11 : 0)].square_full_idx0 / 128 != other.t[y * 12 + (side ? 0 : 11)].square_full_idx0 / 128) return false;
    return outdoor;
}
// Where the land of a map ends, or an unrelated place follows, the same land goes on: the outermost ground is
// repeated, and what stands near the edge is mirrored in place, not turned round. Doors are not repeated, nor what
// stands on other ground than that at the edge (a bridge or a stone would lie in the sea).
struct Look { bool ok; int mean[3], edge[2][5][3], line[4][50][3]; };   // of a ground tile: whole, down its left and right
                               // edge, and the outermost pixels: left, right, top, bottom
Look look(int t) {
    static SDL_Surface *cell;
    Look l = {};
    if (!cell) cell = SDL_CreateRGBSurfaceWithFormat(0, 50, 50, 32, SDL_PIXELFORMAT_RGB888);
    auto *set = t >= 0 && t / 128 < 41 ? dynamic_cast<IOGfxSurfaceSW *>(g_dmod.bgTilesets.slots[t / 128 + 1]) : nullptr;
    if (!cell || !set) return l;
    SDL_Rect src = {t % 128 % 12 * 50, t % 128 / 12 * 50, 50, 50};
    SDL_FillRect(cell, NULL, 0); SDL_BlitSurface(set->image, &src, cell, NULL);
    for (int y = 0; y < 50; y++) {
        const Uint32 *p = reinterpret_cast<const Uint32 *>(static_cast<const Uint8 *>(cell->pixels) + y * cell->pitch);
        for (int x = 0; x < 50; x++) for (int c = 0; c < 3; c++) {
            const int v = p[x] >> (16 - 8 * c) & 255;
            if (x == 0) l.line[0][y][c] = v; if (x == 49) l.line[1][y][c] = v;
            if (y == 0) l.line[2][x][c] = v; if (y == 49) l.line[3][x][c] = v;
            l.mean[c] += v; if (x < 8) l.edge[0][y / 10][c] += v; if (x >= 42) l.edge[1][y / 10][c] += v;
        }
    }
    for (int c = 0; c < 3; c++) { l.mean[c] /= 2500; for (int i = 0; i < 5; i++) { l.edge[0][i][c] /= 80; l.edge[1][i][c] /= 80; } }
    l.ok = true;
    return l;
}
int apart(const int a[3], const int b[3]) { return abs(a[0] - b[0]) + abs(a[1] - b[1]) + abs(a[2] - b[2]); }
bool water(const int c[3]) { return c[2] > c[0] + 40; }
// How badly tile b joins tile a, at b's right or lower end. What the tile set draws side by side belongs together.
int gap(const Look &a, const Look &b, int ta, int tb, bool down) {
    const int (*p)[3] = a.line[down ? 3 : 1], (*q)[3] = b.line[down ? 2 : 0]; int sum = 0;
    for (int i = 1; i < 49; i++) for (int c = 0; c < 3; c++)
        sum += abs(p[i - 1][c] + 2 * p[i][c] + p[i + 1][c] - q[i - 1][c] - 2 * q[i][c] - q[i + 1][c]);
    const bool family = down ? tb == ta + 12 : tb == ta + 1 && tb % 128 % 12;
    return sum / 192 * 2 - (family && ta / 128 == tb / 128 ? 60 : 0);
}
// Three columns beyond a screen's edge, out of its own cells, so that woods and cliffs go on as they are drawn: the
// best joined column next to the last one, and so on. Rows in keep are settled already.
void join(const editor_screen_tilerefs *refs, const Look *l, int side, const bool keep[8], int out[3][8]) {
    std::vector<int> cells;       // each tile once
    int before[8], first[8];
    for (int i = 0; i < 96; i++) {
        bool known = !l[i].ok;
        for (int c : cells) known |= refs[c].square_full_idx0 == refs[i].square_full_idx0;
        if (!known) cells.push_back(i);
    }
    const int n = int(cells.size());
    if (std::all_of(keep, keep + 8, [](bool k) { return k; })) return;
    std::vector<int> across(n * n), down(n * n);
    for (int a = 0; a < n; a++) for (int b = 0; b < n; b++) {
        const int ta = refs[cells[a]].square_full_idx0, tb = refs[cells[b]].square_full_idx0;
        across[a * n + b] = gap(l[cells[a]], l[cells[b]], ta, tb, false); down[a * n + b] = gap(l[cells[a]], l[cells[b]], ta, tb, true);
    }
    for (int row = 0; row < 8; row++) {
        before[row] = 0;
        for (int c = 0; c < n; c++) if (refs[cells[c]].square_full_idx0 == refs[row * 12 + (side ? 11 : 0)].square_full_idx0) before[row] = c;
        first[row] = before[row];
    }
    for (int col = 0; col < 3; col++) {
        std::vector<int> cost(n), next(n), from(8 * n);
        for (int row = 0; row < 8; row++) {
            if (keep[row]) continue;
            const bool above = row && !keep[row - 1];
            for (int c = 0; c < n; c++) {
                int best = 0;
                if (above) {
                    int q = 0;
                    for (int d = 1; d < n; d++) if (cost[d] + down[d * n + c] < cost[q] + down[q * n + c]) q = d;
                    best = cost[q] + down[q * n + c]; from[row * n + c] = q;
                }
                next[c] = best + across[side ? before[row] * n + c : c * n + before[row]] + 3 * apart(l[cells[c]].mean, l[cells[first[row]]].mean)
                    + (refs[cells[c]].square_full_idx0 / 128 != refs[cells[first[row]]].square_full_idx0 / 128 ? 80 : 0);
            }
            cost.swap(next);
            if (row < 7 && !keep[row + 1]) continue;
            int c = int(std::min_element(cost.begin(), cost.end()) - cost.begin());
            for (int y = row; y >= 0 && !keep[y]; y--) { out[col][y] = cells[c]; before[y] = c; c = from[y * n + c]; }
        }
    }
}
// The cell of a screen that goes on beyond each row's end: its own last one, see also join(); where that ends in water or snow, the
// nearest open water or snow, without the bit of shore (96 + a tile if only the tile set has one); none where it ends in the dark.
void go_on(const editor_screen_tilerefs *refs, int side, Look l[96], int columns[3][8]) {
    bool redo[8] = {}, keep[8]; int out[8];
    for (int i = 0; i < 96; i++) {
        int same = 0;
        while (same < i && refs[same].square_full_idx0 != refs[i].square_full_idx0) same++;
        l[i] = same < i ? l[same] : look(refs[i].square_full_idx0);
    }
    for (int row = 0; row < 8; row++) {
        const int last = row * 12 + (side ? 11 : 0); int best = 1000, dark = 0, mean[3] = {};
        for (const int *e : {l[last].edge[side][0], l[last].edge[side][1], l[last].edge[side][2], l[last].edge[side][3], l[last].edge[side][4]})
            for (int c = 0; c < 3; c++) { dark = SDL_max(dark, e[c]); mean[c] += e[c]; }
        for (int &m : mean) m /= 5;
        bool plain = water(mean);       // or snow after a cliff
        if (mean[0] + mean[1] + mean[2] > 540) { plain = true; for (int k = 0; k < 5; k++) plain &= apart(l[last].edge[side][k], mean) <= 25; }
        out[row] = dark < 30 ? -1 : last;
        keep[row] = !l[last].ok || plain || dark < 30;
        if (!l[last].ok || !plain) continue;
        auto fits = [&](const Look &o) {
            int worst = apart(o.mean, mean);
            for (int k = 0; k < 5; k++) for (int e = 0; e < 2; e++) worst = SDL_max(worst, apart(o.edge[e][k], l[last].edge[side][k]));
            return o.ok && worst <= 40;
        };
        for (int i = 0; i < 96; i++) {
            const int far = i == last ? 0 : 1 + abs(i / 12 - row) * 2 + abs(i % 12 - last % 12);
            if (far < best && fits(l[i])) { best = far; out[row] = i; }
        }
        bool alone = false;       // cannot stand beside itself
        for (int k = 0; k < 5; k++) alone |= apart(l[last].edge[0][k], l[last].edge[1][k]) > 60;
        const int set = refs[last].square_full_idx0 / 128 * 128;
        for (int t = set; alone && water(mean) && best == 1000 && t < set + 128; t++) if (fits(look(t))) { best = 0; out[row] = 96 + t; }
        redo[row] = best == 1000 && alone && water(mean) && out[row] == last;
    }
    for (int row = 7; row >= 0; row--) if (redo[row]) {        // as above or below it
        if (row < 7 && !redo[row + 1]) out[row] = out[row + 1]; else if (row && !redo[row - 1]) out[row] = out[row - 1];
    }
    for (int c = 0; c < 3; c++) memcpy(columns[c], out, sizeof out);
    join(refs, l, side, keep, columns);
}
bool begin_own(Side &s, int side) {
    const int here = *pplayer_map;
    if (wide_shape() != SHAPE_SCENERY || here < 1 || here > 768 || g_dmod.map.indoor[here]) return false;
    s.scr = cur_ed_screen; s.own = s.prepared = true;
    static Look l[96];
    go_on(s.scr.t, side, l, s.cell);
    for (editor_sprite &e : s.scr.sprite) {
        if (!e.active) continue;
        const int x = e.x, row = SDL_max(0, SDL_min(7, e.y / 50)), col = SDL_max(0, SDL_min(11, (x - 20) / 50));
        e.x = 640 - x;
        if (e.is_warp || (side ? x < 320 : x > 320) || s.cell[0][row] < 0) { e.active = 0; continue; }
        const Look &under = l[row * 12 + col], beyond = s.cell[0][row] < 96 ? l[s.cell[0][row]] : look(s.cell[0][row] - 96);
        if (!under.ok || !beyond.ok || apart(under.mean, beyond.mean) > 45
            || water(beyond.mean)) e.active = 0;
    }
    return true;
}
void begin(Side &s, int map, int side) {
    clear(s);
    if (map && load_screen_to(g_dmod.map.map_dat.c_str(), g_dmod.map.loc[map], &s.scr) >= 0 && connected(s.scr, side, !g_dmod.map.indoor[map])) s.map = map;
    else if (begin_own(s, side)) s.map = *pplayer_map;
    else return;
    s.state = LOADING; s.asked = SDL_GetPerformanceCounter();
    as_screen(s, [&] {
        for (int j = 1; j <= 99; j++) if (shows(j)) s.seqs.push_back(cur_ed_screen.sprite[j].seq);
    });
}
void paint(Side &s, int side) {
    if (!s.base) s.base = big();
    IOGfxSurface *background = IOGFX_background;
    IOGFX_background = s.base.get();
    IOGFX_background->fillRect(NULL, 0, 0, 0);
    HdPicture ground; const bool hd = hd_ground_side(g_dmod.bgTilesets.slots, s.scr.t, &ground);
    for (int x = 0; x < 96; x++) {
        const int away = side ? x % 12 : 11 - x % 12;      // columns from the edge; three fill the bar
        if (s.own && away > 2) continue;
        const int from = s.own ? s.cell[away][x / 12] : x;
        if (from < 0) continue;
        if (hd && from < 96) hd_ground_cell(ground, from);
        const int t = from < 96 ? s.scr.t[from].square_full_idx0 : from - 96;
        gfx_tiles_draw(g_dmod.bgTilesets.slots, t / 128, t % 128, x);
    }
    // What is cut off at the edge of the current screen goes on here, under the neighbour's own things.
    int rank[MAX_SPRITES_EDITOR], twin[100] = {}; bool paired[100] = {};
    if (!s.own) twins(s.scr, side, twin, s.hidden);
    static editor_screen here; here = cur_ed_screen;
    for (int k = 1; k <= 99; k++) if (twin[k] > 0) {
        bool there = false;
        as_screen(s, [&] { there = shows(k); });
        if (there) paired[twin[k]] = true; else twin[k] = 0;
    }
    screen_rank_editor_sprites(rank);
    for (int i = 0; i < MAX_SPRITES_EDITOR && rank[i] > 0; i++) {
        const editor_sprite &e = cur_ed_screen.sprite[rank[i]];
        if (rank[i] < 100 && e.type == 0 && !paired[rank[i]] && !s.hidden[rank[i]] && shows(rank[i])) put_editor_sprite(rank[i], side ? -600 : 600);
        const int next = s.own && rank[i] < 100 && !e.is_warp && scenery(e.type ? e.brain : 0) && shows(rank[i]) ? row_width(rank[i], side) : 0;
        if (next) put_editor_sprite(rank[i], side ? next - 600 : 600 - next);
        else if (s.own && rank[i] < 100) as_screen(s, [&] { if (shows(rank[i])) put_editor_sprite(rank[i], 0, side ? 1 : -1); });
    }
    if (!s.own) as_screen(s, [&] {
        screen_rank_editor_sprites(rank);
        for (int type = 0; type < 2; type++)
            for (int i = 0; i < MAX_SPRITES_EDITOR && rank[i] > 0; i++)
                if (rank[i] < 100 && cur_ed_screen.sprite[rank[i]].type == type && shows(rank[i])) {
                    // A twin stands where the current screen has it; if that one is live, wide_sprite() draws it.
                    if (twin[rank[i]] < 0) continue;
                    if (!twin[rank[i]]) { put_editor_sprite(rank[i], 0); continue; }
                    const editor_sprite &mine = here.sprite[twin[rank[i]]]; editor_sprite &e = cur_ed_screen.sprite[rank[i]];
                    if (mine.type != 0) continue;
                    e.x = mine.x + (side ? -600 : 600); e.y = mine.y; e.alt = mine.alt;
                    put_editor_sprite(rank[i], 0);
                }
    });
    IOGFX_background = background;
    s.state = READY;
    const double ms = 1000.0 * (SDL_GetPerformanceCounter() - s.asked) / SDL_GetPerformanceFrequency();
    sides_made++; sides_ms += ms; sides_worst = SDL_max(sides_worst, ms);
    if (sides_made % 50 == 0) report();
}
bool work(Side &s, int side, Uint64 until) {      // false: out of time or waiting
    if (s.state != LOADING) return true;
    for (; s.next < s.seqs.size(); s.next++) {
        if (SDL_GetPerformanceCounter() > until) return false;
        check_seq_status(s.seqs[s.next]);
    }
    if (hd_art_on()) {
        if (hd_ground_side_busy(g_dmod.bgTilesets.slots, s.scr.t)) return false;
        if (s.art.empty()) for (int j = 1; j <= 99; j++) {
            const editor_sprite &e = s.scr.sprite[j];
            if (!e.active || e.type > 1 || !scenery(e.type ? e.brain : 0) || e.seq <= 0 || e.seq >= MAX_SEQUENCES
                || e.frame < 1 || e.frame > MAX_FRAMES_PER_SEQUENCE) continue;
            const int pic = seq[e.seq].frame[e.frame];
            auto *k = pic > 0 && pic < MAX_SPRITES ? dynamic_cast<IOGfxSurfaceSW *>(GFX_k[pic].k) : nullptr;
            if (k) s.art.push_back({k->art, k->w, k->h});
        }
        HdPicture p;
        for (const HdWanted &w : s.art) {
            if (hd_art_ready(w.key)) continue;
            if (hd_art_busy(w.key) || SDL_GetPerformanceCounter() > until) return false;
            hd_art_get(w.key, w.w, w.h, &p);
        }
    }
    paint(s, side);
    return true;
}

// The stone of the status bar, for the corners and where there is no neighbour.
void make_panels() {
    check_seq_status(180);
    auto *status = dynamic_cast<IOGfxSurfaceSW *>(GFX_k[seq[180].frame[3]].k);
    const Uint64 from = (status ? status->art : 0) * 4 + (hd_art_on() ? 2 : 0) + (truecolor ? 1 : 0) + 1;
    if (from == panel_from && panel[0]) return;
    panel_from = from;
    for (int s = 0; s < 2; s++) {
        panel[s] = buffer(WIDE_STRIP, 480); beside[s] = buffer(WIDE_STRIP, 480);
        if (!strip[s]) strip[s] = buffer(WIDE_STRIP, 400);
        panel[s]->fillRect(NULL, 0, 0, 0); beside[s]->fillRect(NULL, 0, 0, 0);
        // A stretch of bare stone between the life bar and the weapon. Only in the campaign's own picture.
        if (status && status->w == 640 && status->h == 80) {
            const SDL_Rect stone = {428, 1, 107, 51};
            const int x = s ? 20 : 0;
            for (int y = 0; y < 400; y += 80) { SDL_Rect at = {x, y, WIDE_BAR, 80}; panel[s]->blitStretch(status, &stone, &at); }
            SDL_Rect at = {x, 400, WIDE_BAR, 80}; panel[s]->blitStretch(status, &stone, &at);
            for (at.y = 0; at.y < 480; at.y += 80) beside[s]->blitStretch(status, &stone, &at);
            // Dark beside the screen, darker outwards; the corners meet the dark ends of the status bar.
            for (int i = 0; i < WIDE_BAR; i++) {     // i: distance from the picture
                const int c = s ? 20 + i : WIDE_BAR - 1 - i;
                panel[s]->shade({c, 0, 1, 400}, 90 - i * 70 / WIDE_BAR);
                beside[s]->shade({c, 0, 1, 480}, 90 - i * 70 / WIDE_BAR);
                panel[s]->shade({c, 400, 1, 80}, i < 24 ? 70 + i * 5 : 190 - (i - 24));
            }
        }
        IOGfxSurface *side = GFX_k[seq[180].frame[1 + s]].k;
        if (side && side->w >= 20 && side->h >= 400) {
            SDL_Rect src = {0, 0, 20, 400}, at = {s ? 0 : WIDE_BAR, 0, 20, 400};
            panel[s]->blitNoColorKey(side, &src, &at);
        }
    }
}
// The part of a 600x400 screen that is seen in a strip while it is moved by dx, dy.
void piece(int s, IOGfxSurface *from, int left, int dx, int dy) {
    const SDL_Rect bar = {s ? 620 : -WIDE_BAR, 0, WIDE_STRIP, 400}, at = {20 + dx, dy, 600, 400};
    SDL_Rect r;
    if (!from || !SDL_IntersectRect(&bar, &at, &r)) return;
    SDL_Rect src = {r.x - at.x + left, r.y - at.y, r.w, r.h}, dst = {r.x - bar.x, r.y - bar.y, r.w, r.h};
    strip[s]->blitNoColorKey(from, &src, &dst);
}
void piece(int s, const Side &from, int dx, int dy) {
    if (from.state == READY) piece(s, from.base.get(), 20, dx, dy);
}
void empty(int s) { SDL_Rect r = {0, 0, WIDE_STRIP, 400}; strip[s]->blitNoColorKey(panel[s].get(), &r, NULL); }
bool wide_wanted() { return wide_shape() == SHAPE_SCENERY || wide_shape() == SHAPE_STONE; }
bool playing() { return any_screen && mode == 3 && !covered && !showb.active && stop_entire_game != 1; }
}

int wide_shape() {
    if (!settings_read) {
        settings_read = true;
        FILE *f = fopen(settings_path(), "rb");
        if (f) {
            unsigned char d[6] = {};
            if (fread(d, 1, 6, f) == 5 && !memcmp(d, "FDW1", 4) && d[4] < SHAPES) shape = d[4];
            else log_error("Invalid screen settings; using defaults");
            fclose(f);
        }
    }
    return shape;
}
bool wide_set_shape(int to) {
    wide_shape(); shape = to;
    const unsigned char d[] = {'F', 'D', 'W', '1', (unsigned char)to};
    FILE *f = fopen(settings_temp(), "wb");
    if (!f) return false;
    bool ok = fwrite(d, 1, 5, f) == 5;
    if (fclose(f) != 0) ok = false;
    if (ok && rename(settings_temp(), settings_path()) == 0) return true;
    remove(settings_temp());
    return false;
}

void wide_remember() {
    const int here = live_map;
    if (here < 1 || here > 768) return;
    Seen &s = seen[here];
    s.known = true; s.vision = *pvision;
    for (bool &g : s.gone) g = true;
    for (int h = 1; h <= last_sprite_created; h++)
        if (spr[h].active && spr[h].sp_index > 0 && spr[h].sp_index <= 100 && !spr[h].nodraw) s.gone[spr[h].sp_index] = false;
}
void wide_leave(int dir) {
    if (!wide_wanted()) return;
    clear(kept);
    if (dir == 4 || dir == 6) {
        kept.base = big(); kept.map = *pplayer_map; kept.state = READY; kept.shown = 1; kept.scr = cur_ed_screen;
        kept.base->blit(IOGFX_background, NULL, NULL);
        int rank[MAX_SPRITES_AT_ONCE];
        screen_rank_game_sprites(rank);
        for (int i = 0; i <= last_sprite_created && i < MAX_SPRITES_AT_ONCE; i++) {
            const int h = rank[i];
            if (h > 1 && spr[h].active && !spr[h].disabled && scenery(spr[h].brain) && spr[h].sp_index > 0) draw_sprite_game(kept.base.get(), h);
        }
    }
    for (int s = 0; s < 2; s++) move(old[s], now[s]);
}
void wide_screen() {
    any_screen = true; covered = picture = false; live_map = *pplayer_map;
    if (!wide_wanted()) return;
    for (int s = 0; s < 2; s++) {
        const int to = neighbour(s);
        if (to && now[s].map == to && !now[s].own) continue;
        if (to && kept.map == to && !reaches(s) && connected(kept.scr, s, !g_dmod.map.indoor[to])) move(now[s], kept); else begin(now[s], to, s);
    }
    clear(kept);
}
void wide_forget() {
    for (int s = 0; s < 2; s++) { clear(now[s]); clear(old[s]); }
    clear(kept); memset(seen, 0, sizeof seen); live_map = 0; any_screen = false;
}
void wide_covered(bool p) { covered = true; picture = p; }
void wide_tick() {
    const Uint32 t = SDL_GetTicks(), passed = SDL_min(t - last_tick, 100u); last_tick = t;
    if (!wide_wanted() || !playing()) return;
    const Uint64 until = SDL_GetPerformanceCounter() + SDL_GetPerformanceFrequency() * (transition_in_progress ? 12 : 4) / 1000;
    for (int s = 0; s < 2; s++) {
        if (now[s].state == READY && now[s].shown < 1) now[s].shown = SDL_min(1.f, now[s].shown + passed / 200.f);
        if (now[s].state == LOADING && work(now[s], s, until) && now[s].state == READY && transition_in_progress) now[s].shown = 1;
    }
}
void wide_compose(bool leaving) {
    if (!wide_wanted() || !playing()) return;
    scrolling = false;
    if (!leaving) for (int s = 0; s < 2; s++) clear(old[s]);
    make_panels();
    for (int s = 0; s < 2; s++) { empty(s); piece(s, now[s], s ? 600 : -600, 0); }
}
void wide_sprite(int h) {
    if (!wide_wanted() || !playing() || (now[0].state != READY && now[1].state != READY)) return;
    rect box, real;
    if (spr[h].brain == 8 || spr[h].nodraw == 1 || !get_box(h, &box, &real, true)) return;
    for (int s = 0; s < 2; s++) {
        if (now[s].state != READY || (s ? box.right <= 620 : box.left >= 20)) continue;
        if (spr[h].sp_index > 0 && spr[h].sp_index < 100 && now[s].hidden[spr[h].sp_index]) continue;
        const int dx = s ? -620 : WIDE_BAR, l = playl, r = playx;
        spr[h].x += dx; playl = 0; playx = WIDE_STRIP;
        draw_sprite_game(strip[s].get(), h);
        spr[h].x -= dx; playl = l; playx = r;
    }
}
bool wide_waiting() {
    const Uint64 at = SDL_GetPerformanceCounter(), limit = SDL_GetPerformanceFrequency() * 150 / 1000;
    if (scrolling || !wide_wanted() || !playing()) return false;
    for (const Side &s : now) if (s.state == LOADING && at - s.asked < limit) return true;
    return false;
}
void wide_scroll(int dir, int m) {
    if (!wide_wanted() || !playing()) return;
    scrolling = true;
    make_panels();
    for (int s = 0; s < 2; s++) {
        empty(s);
        if (dir == 6 || dir == 4) {
            const int d = dir == 6 ? 1 : -1;
            piece(s, old[dir == 4], -d * (600 + m), 0);
            piece(s, IOGFX_tmp1, 0, -d * m, 0);
            piece(s, IOGFX_tmp2, 0, d * (600 - m), 0);
            piece(s, now[dir == 6], d * (1200 - m), 0);
        } else {
            const int d = dir == 8 ? 1 : -1, x = s ? 600 : -600;
            piece(s, old[s], x, d * m);
            piece(s, now[s], x, d * (m - 400));
        }
    }
}
void wide_quit() {
    report(); sides_made = 0; sides_ms = sides_worst = 0;
    wide_forget(); spare.clear(); panel_from = 0;
    for (int s = 0; s < 2; s++) { strip[s].reset(); panel[s].reset(); beside[s].reset(); }
}
bool wide_fill = false;
bool wide_show(WideSide side[2]) {
    if (wide_wanted() && (showb.active || (covered && picture)) && stop_entire_game != 1) {
        make_panels();
        for (int s = 0; s < 2; s++) side[s] = {beside[s].get(), nullptr, 0.f, 1.f, false, true};
        return true;
    }
    if (!wide_wanted() || !playing() || !panel[0]) return false;
    for (int s = 0; s < 2; s++)
        side[s] = {panel[s].get(), strip[s].get(), scrolling ? 1.f : now[s].state == READY ? now[s].shown : 0.f, 1.f, screenlock == 1, false};
    return true;
}
#endif
