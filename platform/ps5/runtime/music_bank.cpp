// SPDX-License-Identifier: GPL-3.0-or-later
// DLS to SF2 conversion, ported from the FD-AUD-02 "B3" script. Rounding, record order and names
// follow that script exactly: the output must stay byte-identical to the qualified bank.
#include "music_bank.h"
#include "../data_root.h"
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <map>
#include <string>
#include <sys/stat.h>
#include <tuple>
#include <unistd.h>
#include <zlib.h>

namespace {
typedef std::vector<uint8_t> Bytes;

struct Span { const uint8_t *p; size_t n; };

struct Reader {
	bool ok = true;
	uint32_t u32(Span s, size_t at) {
		if (at > s.n || s.n - at < 4) { ok = false; return 0; }
		return s.p[at] | s.p[at + 1] << 8 | s.p[at + 2] << 16 | (uint32_t)s.p[at + 3] << 24;
	}
	uint16_t u16(Span s, size_t at) {
		if (at > s.n || s.n - at < 2) { ok = false; return 0; }
		return (uint16_t)(s.p[at] | s.p[at + 1] << 8);
	}
	struct Chunk { char tag[4]; char type[4]; Span body; size_t offset; }; // offset: of the header in the parent
	// Chunks inside `s`, starting at `at`. LIST and RIFF bodies keep their 4-byte type.
	std::vector<Chunk> chunks(Span s, size_t at) {
		std::vector<Chunk> out;
		while (ok && at + 8 <= s.n) {
			Chunk c = {};
			memcpy(c.tag, s.p + at, 4);
			const size_t n = u32(s, at + 4);
			if (n > s.n - at - 8) { ok = false; break; }
			c.body = Span{s.p + at + 8, n};
			c.offset = at;
			if (!memcmp(c.tag, "LIST", 4) || !memcmp(c.tag, "RIFF", 4)) {
				if (n < 4) { ok = false; break; }
				memcpy(c.type, c.body.p, 4);
			}
			out.push_back(c);
			at += 8 + n + (n & 1);
		}
		return out;
	}
};
typedef Reader::Chunk Chunk;

const Chunk *find(const std::vector<Chunk> &v, const char *tag, const char *type = nullptr) {
	for (const Chunk &c : v)
		if (!memcmp(c.tag, tag, 4) && (!type || !memcmp(c.type, type, 4))) return &c;
	return nullptr;
}

void put16(Bytes &b, long v) { b.push_back((uint8_t)v); b.push_back((uint8_t)(v >> 8)); }
void put32(Bytes &b, uint32_t v) { put16(b, v & 0xffff); put16(b, v >> 16); }
void put_name(Bytes &b, const std::string &s) {
	for (size_t i = 0; i < 20; ++i) b.push_back(i < 19 && i < s.size() ? ((uint8_t)s[i] < 128 ? s[i] : '?') : 0);
}
void put_gen(Bytes &b, int op, long v) { put16(b, op); put16(b, v); }
void put_chunk(Bytes &b, const char *tag, const Bytes &body) {
	b.insert(b.end(), tag, tag + 4);
	put32(b, (uint32_t)body.size());
	b.insert(b.end(), body.begin(), body.end());
	if (body.size() & 1) b.push_back(0);
}
long clamp(long lo, long hi, long v) { return v < lo ? lo : v > hi ? hi : v; }
long even_round(double v) { return (long)nearbyint(v); } // halves go to the even number, as in the script

std::string info_name(Reader &r, const std::vector<Chunk> &cs) {
	const Chunk *info = find(cs, "LIST", "INFO");
	if (!info) return "";
	const std::vector<Chunk> in = r.chunks(info->body, 4);
	const Chunk *name = find(in, "INAM");
	if (!name) return "";
	return std::string((const char *)name->body.p, strnlen((const char *)name->body.p, name->body.n));
}

struct Sample { bool present = false, loop = false; uint16_t root = 0; int16_t fine = 0; int32_t gain = 0; uint32_t start = 0, length = 0; };
Sample wsmp(Reader &r, const std::vector<Chunk> &cs) {
	Sample s;
	const Chunk *c = find(cs, "wsmp");
	if (!c) return s;
	s.present = true;
	const uint32_t size = r.u32(c->body, 0);
	s.root = r.u16(c->body, 4);
	s.fine = (int16_t)r.u16(c->body, 6);
	s.gain = (int32_t)r.u32(c->body, 8);
	if (r.u32(c->body, 16)) {
		s.loop = true;
		s.start = r.u32(c->body, (size_t)size + 8);
		s.length = r.u32(c->body, (size_t)size + 12);
	}
	return s;
}

struct Wave { std::string name; uint32_t rate, frames, start; Sample sample; };

struct Connection { uint16_t source, control, destination, transform; int32_t scale; };
typedef std::vector<Connection> Articulation;
// Several entries for one connection: the last value counts, in the first one's position.
void merge(Articulation &a, const Connection &c) {
	for (Connection &o : a)
		if (o.source == c.source && o.control == c.control && o.destination == c.destination && o.transform == c.transform) { o.scale = c.scale; return; }
	a.push_back(c);
}
Articulation articulation(Reader &r, const std::vector<Chunk> &cs) {
	Articulation last;
	for (const Chunk &l : cs) {
		if (memcmp(l.tag, "LIST", 4)) continue;
		for (const Chunk &c : r.chunks(l.body, 4)) {
			if (memcmp(c.tag, "art1", 4)) continue;
			last.clear();
			const size_t size = r.u32(c.body, 0), n = r.u32(c.body, 4);
			for (size_t i = 0; i < n && r.ok; ++i) {
				const size_t at = size + 12 * i;
				merge(last, Connection{r.u16(c.body, at), r.u16(c.body, at + 2), r.u16(c.body, at + 4), r.u16(c.body, at + 6), (int32_t)r.u32(c.body, at + 8)});
			}
		}
	}
	return last;
}

struct Static { int destination, op; long low, high; };
const Static statics[] = {
	{4, 17, -500, 500}, {260, 22, -16000, 4500}, {261, 21, -12000, 5000}, {518, 34, -12000, 8000}, {519, 36, -12000, 8000},
	{521, 38, -12000, 8000}, {522, 37, 0, 1440}, {778, 26, -12000, 8000}, {779, 28, -12000, 8000}, {781, 30, -12000, 8000}, {782, 29, 0, 1000}};
struct Dynamic { int source, control, destination, a, b; };
const Dynamic directs[] = {{1, 0, 1, 13, 960}, {1, 0, 3, 5, 12000}, {5, 0, 3, 7, 12000}};                                                   // a: generator, b: limit
const Dynamic modulators[] = {{2, 0, 518, 2, 34}, {2, 0, 778, 2, 26}, {3, 0, 519, 3, 36}, {3, 0, 779, 3, 28}, {1, 129, 3, 129, 5}}; // a: SF2 source, b: generator

void put_articulation(const Articulation &all, Bytes &igen, Bytes &imod) {
	for (const Connection &c : all) {
		const double v = c.scale / 65536.0;
		if (c.transform) continue;
		if (!c.source && !c.control) {
			for (const Static &s : statics) {
				if (s.destination != c.destination) continue;
				double x = v;
				if (s.destination == 522) x = -200 * log10(fmax(v / 1000, 1e-8));
				else if (s.destination == 782) x = 1000 - v;
				put_gen(igen, s.op, clamp(s.low, s.high, even_round(x)));
			}
			continue;
		}
		for (const Dynamic &d : directs)
			if (d.source == c.source && d.control == c.control && d.destination == c.destination)
				put_gen(igen, d.a, clamp(-d.b, d.b, even_round(v) * (d.a == 13 ? -1 : 1)));
		for (const Dynamic &m : modulators)
			if (m.source == c.source && m.control == c.control && m.destination == c.destination) {
				put16(imod, m.a); put16(imod, m.b); put16(imod, clamp(-32768, 32767, even_round(v))); put16(imod, 0); put16(imod, 0);
			}
	}
}
}

bool music_bank_convert(const std::vector<uint8_t> &dls, std::vector<uint8_t> &sf2) {
	Reader r;
	sf2.clear();
	const std::vector<Chunk> file = r.chunks(Span{dls.data(), dls.size()}, 0);
	if (!r.ok || file.empty() || memcmp(file[0].tag, "RIFF", 4) || memcmp(file[0].type, "DLS ", 4)) return false;
	const std::vector<Chunk> root = r.chunks(file[0].body, 4);
	const Chunk *pool = find(root, "LIST", "wvpl"), *cues = find(root, "ptbl"), *list = find(root, "LIST", "lins");
	if (!r.ok || !pool || !cues || !list) return false;

	Bytes smpl, phdr, pbag, pgen, inst, ibag, igen, imod, shdr;
	smpl.reserve(dls.size());
	std::vector<Wave> waves;
	std::map<uint32_t, size_t> by_offset;
	for (const Chunk &c : r.chunks(pool->body, 4)) {
		if (memcmp(c.type, "wave", 4)) return false;
		const std::vector<Chunk> cs = r.chunks(c.body, 4);
		const Chunk *fmt = find(cs, "fmt "), *data = find(cs, "data");
		if (!r.ok || !fmt || !data || r.u16(fmt->body, 2) != 1 || r.u16(fmt->body, 14) != 16 || r.u16(fmt->body, 12) != 2 || data->body.n & 1) return false;
		by_offset[(uint32_t)(c.offset - 4)] = waves.size();
		waves.push_back(Wave{info_name(r, cs), r.u32(fmt->body, 4), (uint32_t)(data->body.n / 2), (uint32_t)(smpl.size() / 2), wsmp(r, cs)});
		smpl.insert(smpl.end(), data->body.p, data->body.p + data->body.n);
		smpl.insert(smpl.end(), 92, 0);
	}

	const size_t cue_size = r.u32(cues->body, 0);
	const uint32_t cue_count = r.u32(cues->body, 4);
	std::map<std::tuple<size_t, uint16_t, int16_t, uint32_t, uint32_t>, uint32_t> headers;
	unsigned instruments = 0;
	for (const Chunk &c : r.chunks(list->body, 4)) {
		const std::vector<Chunk> cs = r.chunks(c.body, 4);
		const Chunk *insh = find(cs, "insh"), *regions = find(cs, "LIST", "lrgn");
		if (!r.ok || !insh || !regions) return false;
		const std::string name = info_name(r, cs);
		const Articulation shared = articulation(r, cs);
		put_name(phdr, name);
		put16(phdr, r.u32(insh->body, 8));
		put16(phdr, r.u32(insh->body, 4) & 0x80000000u ? 128 : 0);
		put16(phdr, pbag.size() / 4);
		phdr.insert(phdr.end(), 12, 0);
		put16(pbag, pgen.size() / 4); put16(pbag, 0);
		put_gen(pgen, 41, instruments++);
		put_name(inst, name); put16(inst, ibag.size() / 4);

		for (const Chunk &region : r.chunks(regions->body, 4)) {
			const std::vector<Chunk> rc = r.chunks(region.body, 4);
			const Chunk *rgnh = find(rc, "rgnh"), *wlnk = find(rc, "wlnk");
			if (!r.ok || !rgnh || !wlnk) return false;
			const uint32_t cue = r.u32(wlnk->body, 8);
			if (cue >= cue_count) return false;
			const auto wave = by_offset.find(r.u32(cues->body, cue_size + 4 * (size_t)cue));
			if (!r.ok || wave == by_offset.end()) return false;
			const Wave &w = waves[wave->second];
			Sample s = wsmp(r, rc);
			if (!s.present) s = w.sample;
			if (!r.ok || !s.present || (s.loop ? (uint64_t)s.start + s.length > w.frames : w.frames < 16)) return false;
			const uint32_t end = w.start + w.frames, lo = w.start + (s.loop ? s.start : 8), hi = s.loop ? lo + s.length : end - 8;
			const auto header = headers.insert({std::make_tuple(wave->second, s.root, s.fine, lo, hi), (uint32_t)headers.size()});
			if (header.second) {
				put_name(shdr, w.name);
				put32(shdr, w.start); put32(shdr, end); put32(shdr, lo); put32(shdr, hi); put32(shdr, w.rate);
				shdr.push_back((uint8_t)s.root); shdr.push_back(0); put16(shdr, 0); put16(shdr, 1);
			}
			put16(ibag, igen.size() / 4); put16(ibag, imod.size() / 10);
			put_gen(igen, 43, r.u16(rgnh->body, 0) | r.u16(rgnh->body, 2) << 8);
			put_gen(igen, 44, r.u16(rgnh->body, 4) | r.u16(rgnh->body, 6) << 8);
			put_gen(igen, 48, clamp(0, 1440, even_round(-(double)s.gain / 65536)));
			put_gen(igen, 52, s.fine);
			put_gen(igen, 54, s.loop);
			Articulation all = shared;
			for (const Connection &x : articulation(r, rc)) merge(all, x);
			put_articulation(all, igen, imod);
			const uint16_t group = r.u16(rgnh->body, 10);
			if (group) put_gen(igen, 57, group);
			put_gen(igen, 53, header.first->second);
		}
	}
	// SF2 indexes these tables with 16 bits.
	if (!r.ok || !instruments || pbag.size() / 4 > 65535 || ibag.size() / 4 > 65535 || igen.size() / 4 > 65535 || imod.size() / 10 > 65535 || headers.size() > 65535) return false;

	put_name(phdr, "EOP"); put16(phdr, 0); put16(phdr, 0); put16(phdr, pbag.size() / 4); phdr.insert(phdr.end(), 12, 0);
	put16(pbag, pgen.size() / 4); put16(pbag, 0); put_gen(pgen, 0, 0);
	put_name(inst, "EOI"); put16(inst, ibag.size() / 4);
	put16(ibag, igen.size() / 4); put16(ibag, imod.size() / 10); put_gen(igen, 0, 0);
	imod.insert(imod.end(), 10, 0);
	put_name(shdr, "EOS"); shdr.insert(shdr.end(), 26, 0);

	const auto text = [](const char *s, size_t n) { return Bytes(s, s + n); };
	Bytes info = text("INFO", 4), sdta = text("sdta", 4), pdta = text("pdta", 4);
	put_chunk(info, "ifil", Bytes{2, 0, 1, 0});
	put_chunk(info, "isng", text("EMU8000", 8));
	put_chunk(info, "INAM", text("HD experimental B3\0", 20));
	put_chunk(sdta, "smpl", smpl);
	Bytes().swap(smpl);
	put_chunk(pdta, "phdr", phdr); put_chunk(pdta, "pbag", pbag); put_chunk(pdta, "pmod", Bytes(10, 0)); put_chunk(pdta, "pgen", pgen);
	put_chunk(pdta, "inst", inst); put_chunk(pdta, "ibag", ibag); put_chunk(pdta, "imod", imod); put_chunk(pdta, "igen", igen); put_chunk(pdta, "shdr", shdr);
	const size_t total = 4 + 8 + info.size() + 8 + sdta.size() + 8 + pdta.size();
	sf2.reserve(total + 8);
	sf2 = text("RIFF", 4); put32(sf2, (uint32_t)total);
	sf2.insert(sf2.end(), {'s', 'f', 'b', 'k'});
	put_chunk(sf2, "LIST", info); put_chunk(sf2, "LIST", sdta); put_chunk(sf2, "LIST", pdta);
	return true;
}

static void note(const char *what, int error, long ms) {
	char line[160];
	const int n = snprintf(line, sizeof line, "music bank: %s errno=%d ms=%ld\n", what, error, ms);
	const int fd = open(FD_DATA_PATH("/startup.log"), O_WRONLY | O_CREAT | O_APPEND, 0666);
	if (fd < 0) return;
	if (n > 0) (void)!write(fd, line, n < (int)sizeof line ? n : sizeof line - 1);
	close(fd);
}

void music_bank_prepare(void) {
	static const char *const source = FD_DATA_PATH("/dink/midi/GeneralUser GS 1.471_With Chaos Drums.dls");
	static const char *const folder = FD_DATA_PATH("/soundfont"), *const bank = FD_DATA_PATH("/soundfont/dink.sf2"), *const part = FD_DATA_PATH("/soundfont/dink.sf2.tmp");
	static const size_t source_size = 43269346, bank_size = 43138822;
	static const unsigned long bank_crc = 0x27803b0f;
	struct stat st;
	// Only calls that working titles already use: lstat and fsync are unproven there.
	int fd = open(bank, O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
	if (fd >= 0) { close(fd); return; } // the player's file, whatever it is
	if (errno != ENOENT) { note("cannot check for a bank", errno, 0); return; }
	struct timespec t0, t1;
	clock_gettime(CLOCK_MONOTONIC, &t0);
	const auto ms = [&] { clock_gettime(CLOCK_MONOTONIC, &t1); return (long)((t1.tv_sec - t0.tv_sec) * 1000 + (t1.tv_nsec - t0.tv_nsec) / 1000000); };

	fd = open(source, O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
	if (fd < 0) { note("no HD bank to convert", errno, 0); return; }
	if (fstat(fd, &st) || !S_ISREG(st.st_mode) || (size_t)st.st_size != source_size) { close(fd); note("HD bank is a different version", 0, 0); return; }
	Bytes dls(source_size), sf2;
	size_t got = 0;
	while (got < dls.size()) {
		const ssize_t n = read(fd, dls.data() + got, dls.size() - got);
		if (n < 0 && errno == EINTR) continue;
		if (n <= 0) break;
		got += n;
	}
	close(fd);
	if (got != dls.size()) { note("HD bank could not be read", errno, ms()); return; }
	if (!music_bank_convert(dls, sf2) || sf2.size() != bank_size || crc32(crc32(0, nullptr, 0), sf2.data(), (uInt)sf2.size()) != bank_crc) {
		note("HD bank is damaged", 0, ms());
		return;
	}
	if (mkdir(folder, 0777) && errno != EEXIST) { note("cannot create folder", errno, ms()); return; }
	unlink(part); // left by an interrupted attempt
	fd = open(part, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0666);
	if (fd < 0) { note("cannot create file", errno, ms()); return; }
	size_t done = 0;
	int error = 0;
	while (done < sf2.size() && !error) {
		const ssize_t n = write(fd, sf2.data() + done, sf2.size() - done);
		if (n > 0) done += n;
		else if (n == 0) error = EIO;
		else if (errno != EINTR) error = errno;
	}
	if (close(fd) && !error) error = errno;
	if (!error && rename(part, bank)) error = errno;
	if (error) unlink(part);
	note(error ? "cannot save" : "ready", error, ms());
}
