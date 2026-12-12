#include "isowrite.h"
#include "deflate.h"
#include "fsutil.h"

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <algorithm>
#include <map>
#include <memory>

namespace iso {

enum { SECTOR = 2048 };

// ---- EBOOT.PBP and PARAM.SFO ----

namespace {

uint32_t rd32(const uint8_t *p) { return p[0] | p[1]<<8 | p[2]<<16 | (uint32_t)p[3]<<24; }
uint16_t rd16(const uint8_t *p) { return p[0] | p[1]<<8; }

// a value of a PARAM.SFO: true when found (a string in str, a number in num)
bool
sfoValue(const std::vector<uint8_t> &sfo, const char *key, std::string *str, uint32_t *num)
{
	if(sfo.size() < 20 || memcmp(sfo.data(), "\0PSF", 4) != 0) return false;
	uint32_t keys = rd32(&sfo[8]), data = rd32(&sfo[12]), n = rd32(&sfo[16]);
	for(uint32_t i = 0; i < n && 20 + i*16 + 16 <= sfo.size(); i++){
		const uint8_t *e = &sfo[20 + i*16];
		uint32_t ko = keys + rd16(e), fmt = rd16(e + 2), len = rd32(e + 4), dof = data + rd32(e + 12);
		if(ko >= sfo.size() || dof + len > sfo.size()) continue;
		if(strncmp((const char*)&sfo[ko], key, sfo.size() - ko) != 0) continue;
		if(fmt == 0x0404 && num && len >= 4){ *num = rd32(&sfo[dof]); return true; }
		if(fmt != 0x0404 && str){ str->assign((const char*)&sfo[dof], strnlen((const char*)&sfo[dof], len)); return true; }
	}
	return false;
}

}

bool
readPbp(const std::string &path, Pbp &pbp, std::string &error)
{
	std::vector<uint8_t> d;
	if(!fs::readAll(path, d)){ error = "can't read " + path; return false; }
	if(d.size() < 40 || memcmp(d.data(), "\0PBP", 4) != 0){ error = path + " isn't an EBOOT.PBP"; return false; }
	uint32_t off[9];
	for(int i = 0; i < 8; i++) off[i] = rd32(&d[8 + i*4]);
	off[8] = d.size();
	for(int i = 0; i < 8; i++)
		if(off[i] > off[i+1] || off[i+1] > d.size()){ error = path + " is broken"; return false; }
	auto part = [&](int i) { return std::vector<uint8_t>(d.begin() + off[i], d.begin() + off[i+1]); };
	pbp.sfo = part(0);
	pbp.icon0 = part(1);
	pbp.icon1 = part(2);
	pbp.pic0 = part(3);
	pbp.pic1 = part(4);
	pbp.snd0 = part(5);
	pbp.program = part(6);
	if(pbp.program.size() < 4){ error = path + " has no program in it"; return false; }
	if(!sfoValue(pbp.sfo, "TITLE", &pbp.title, nullptr)) pbp.title = "GTA San Andreas";
	uint32_t ms = 0;
	pbp.memsize = sfoValue(pbp.sfo, "MEMSIZE", nullptr, &ms) && ms == 1;
	return true;
}

std::vector<uint8_t>
umdSfo(const Pbp &pbp, const char *discId)
{
	struct Entry { const char *key; bool isInt; uint32_t num; std::string str; uint32_t max; };
	std::vector<Entry> e = {	// (sorted by key, as the PSP wants)
		{ "BOOTABLE", true, 1, "", 4 },
		{ "CATEGORY", false, 0, "UG", 4 },
		{ "DISC_ID", false, 0, discId, 16 },
		{ "DISC_NUMBER", true, 1, "", 4 },
		{ "DISC_TOTAL", true, 1, "", 4 },
		{ "DISC_VERSION", false, 0, "1.00", 8 },
		{ "MEMSIZE", true, 1, "", 4 },
		{ "PARENTAL_LEVEL", true, 1, "", 4 },
		{ "PSP_SYSTEM_VER", false, 0, "1.00", 8 },
		{ "REGION", true, 0x8000, "", 4 },
		{ "TITLE", false, 0, pbp.title, 128 },
	};
	if(!pbp.memsize)
		e.erase(e.begin() + 6);
	std::vector<uint8_t> keys, data;
	std::vector<uint8_t> index;
	auto put16 = [](std::vector<uint8_t> &v, uint32_t x) { v.push_back(x & 0xFF); v.push_back(x >> 8 & 0xFF); };
	auto put32 = [](std::vector<uint8_t> &v, uint32_t x) { for(int i = 0; i < 4; i++) v.push_back(x >> (8*i) & 0xFF); };
	for(Entry &x : e){
		put16(index, keys.size());
		put16(index, x.isInt ? 0x0404 : 0x0204);
		uint32_t len = x.isInt ? 4 : x.str.size() + 1;
		if(len > x.max) x.max = (len + 3) & ~3u;
		put32(index, len);
		put32(index, x.max);
		put32(index, data.size());
		keys.insert(keys.end(), x.key, x.key + strlen(x.key) + 1);
		size_t at = data.size();
		data.resize(at + x.max, 0);
		if(x.isInt) for(int i = 0; i < 4; i++) data[at + i] = x.num >> (8*i) & 0xFF;
		else memcpy(&data[at], x.str.c_str(), x.str.size());
	}
	while(keys.size() & 3) keys.push_back(0);
	std::vector<uint8_t> sfo = { 0, 'P', 'S', 'F', 1, 1, 0, 0 };
	uint32_t keyStart = 20 + index.size();
	put32(sfo, keyStart);
	put32(sfo, keyStart + keys.size());
	put32(sfo, e.size());
	sfo.insert(sfo.end(), index.begin(), index.end());
	sfo.insert(sfo.end(), keys.begin(), keys.end());
	sfo.insert(sfo.end(), data.begin(), data.end());
	return sfo;
}

// ---- the image ----

namespace {

struct Dir {
	std::string name;
	Dir *parent = nullptr;
	std::map<std::string, std::unique_ptr<Dir>> dirs;
	std::map<std::string, File*> files;
	uint32_t lba = 0, size = 0, number = 0;
};

void both16(uint8_t *p, uint16_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 8; p[3] = v; }
void both32(uint8_t *p, uint32_t v) {
	for(int i = 0; i < 4; i++){ p[i] = v >> (8*i); p[7-i] = v >> (8*i); }
}
void le32(uint8_t *p, uint32_t v) { for(int i = 0; i < 4; i++) p[i] = v >> (8*i); }
void be32(uint8_t *p, uint32_t v) { for(int i = 0; i < 4; i++) p[3-i] = v >> (8*i); }
void be16(uint8_t *p, uint16_t v) { p[0] = v >> 8; p[1] = v; }
void le16(uint8_t *p, uint16_t v) { p[0] = v; p[1] = v >> 8; }
void text(uint8_t *p, size_t n, const char *s) { memset(p, ' ', n); memcpy(p, s, std::min(n, strlen(s))); }

uint32_t secs(int64_t bytes) { return (uint32_t)((bytes + SECTOR - 1) / SECTOR); }

// a directory record (len: 33 + name, even)
size_t
record(uint8_t *p, const std::string &name, uint32_t lba, uint32_t size, bool dir, const uint8_t date[7])
{
	size_t n = 33 + name.size();
	if(n & 1) n++;
	memset(p, 0, n);
	p[0] = n;
	both32(p + 2, lba);
	both32(p + 10, size);
	memcpy(p + 18, date, 7);
	p[25] = dir ? 2 : 0;
	both16(p + 28, 1);
	p[32] = name.size();
	memcpy(p + 33, name.data(), name.size());
	return n;
}

size_t recordSize(const std::string &name) { size_t n = 33 + name.size(); return n + (n & 1); }

// a directory's records: '.', '..', then its entries sorted; none crosses
// a sector, so its size is counted sector by sector
uint32_t
dirSize(const Dir &d)
{
	uint32_t at = 0;
	auto add = [&](size_t n) {
		if(at % SECTOR + n > SECTOR) at = (at / SECTOR + 1) * SECTOR;
		at += n;
	};
	add(34);
	add(34);
	// (dirs and files share the sorted order)
	std::vector<std::string> names;
	for(auto &kv : d.dirs) names.push_back(kv.first);
	for(auto &kv : d.files) names.push_back(kv.first);
	for(auto &n : names) add(recordSize(n));
	return secs(at) * SECTOR;
}

// the sectors go to a file as they are (ISO) or compressed block by block (CSO)
struct Sink {
	FILE *f = nullptr;
	bool cso = false;
	std::vector<uint32_t> index;	// CSO: where each block starts (>> align), top bit: stored
	uint64_t pos = 0;	// CSO: bytes written
	int align = 0;
	std::vector<uint8_t> packed;
	bool ok = true;
	bool put(const uint8_t *s) {
		if(!cso){
			ok = ok && fwrite(s, SECTOR, 1, f) == 1;
			return ok;
		}
		while(pos & ((1u << align) - 1)){
			fputc(0, f);
			pos++;
		}
		uint32_t at = (uint32_t)(pos >> align);
		if(deflate::compress(s, SECTOR, packed)){
			index.push_back(at);
			ok = ok && fwrite(packed.data(), packed.size(), 1, f) == 1;
			pos += packed.size();
		}else{
			index.push_back(at | 0x80000000u);
			ok = ok && fwrite(s, SECTOR, 1, f) == 1;
			pos += SECTOR;
		}
		return ok;
	}
};

}

bool
write(std::vector<File> &files, const std::string &out, bool cso, const char *volumeId,
	Listener &listener, std::string &error)
{
	// the tree, names in upper case
	Dir root;
	int64_t totalBytes = 0;
	for(File &f : files){
		if(!f.src.empty()){
			f.size = fs::size(f.src);
			if(f.size < 0){ error = "can't read " + f.src; return false; }
		}else
			f.size = f.data.size();
		if(f.size > 0xFFFFFFFFll){ error = f.path + " is too big for an ISO"; return false; }
		totalBytes += f.size;
		std::string p = f.path;
		for(char &c : p){
			if(c == '\\') c = '/';
			if(c >= 'a' && c <= 'z') c -= 32;
		}
		Dir *d = &root;
		size_t start = 0;
		for(;;){
			size_t slash = p.find('/', start);
			std::string part = p.substr(start, slash == std::string::npos ? std::string::npos : slash - start);
			if(part.empty() || part.size() > 31){
				error = "the name " + part + " (in " + f.path + ") can't go into an ISO (1 to 31 characters)";
				return false;
			}
			if(slash == std::string::npos){
				if(d->files.count(part) || d->dirs.count(part)){
					error = "two files named " + f.path + " (the ISO's names are upper case)";
					return false;
				}
				d->files[part] = &f;
				break;
			}
			if(d->files.count(part)){ error = part + " is a file and a folder"; return false; }
			std::unique_ptr<Dir> &sub = d->dirs[part];
			if(!sub){
				sub.reset(new Dir);
				sub->name = part;
				sub->parent = d;
			}
			d = sub.get();
			start = slash + 1;
		}
	}

	// the directories breadth first (the path table's order), numbered from 1
	std::vector<Dir*> order = { &root };
	root.parent = &root;
	for(size_t i = 0; i < order.size(); i++)
		for(auto &kv : order[i]->dirs)
			order.push_back(kv.second.get());
	for(size_t i = 0; i < order.size(); i++)
		order[i]->number = i + 1;
	// path table (the same size little and big endian)
	uint32_t ptSize = 0;
	for(Dir *d : order){
		size_t n = d == &root ? 1 : d->name.size();
		ptSize += 8 + n + (n & 1);
	}
	uint32_t ptSecs = secs(ptSize);
	uint32_t lba = 18;
	uint32_t ptL = lba, ptM = lba + ptSecs;
	lba += 2*ptSecs;
	for(Dir *d : order){
		d->size = dirSize(*d);
		d->lba = lba;
		lba += d->size / SECTOR;
	}
	// the files in the order of the tree
	std::vector<File*> fileOrder;
	std::map<File*, uint32_t> fileLba;
	for(Dir *d : order)
		for(auto &kv : d->files){
			fileOrder.push_back(kv.second);
			fileLba[kv.second] = lba;
			lba += secs(kv.second->size);
		}
	uint32_t volume = lba;

	time_t now = time(nullptr);
	struct tm t = *gmtime(&now);
	uint8_t date[7] = { (uint8_t)t.tm_year, (uint8_t)(t.tm_mon + 1), (uint8_t)t.tm_mday,
		(uint8_t)t.tm_hour, (uint8_t)t.tm_min, (uint8_t)t.tm_sec, 0 };
	char ldate[80];
	snprintf(ldate, sizeof(ldate), "%04d%02d%02d%02d%02d%02d00", t.tm_year + 1900, t.tm_mon + 1,
		t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec);

	Sink sink;
	sink.cso = cso;
	sink.f = fs::open(out, "wb");
	if(sink.f == nullptr){ error = "can't write " + out; return false; }
	std::vector<char> vbuf(1 << 20);
	setvbuf(sink.f, vbuf.data(), _IOFBF, vbuf.size());
	uint64_t isoBytes = (uint64_t)volume * SECTOR;
	if(cso){
		// offsets >> align have to stay below 2 GB (the top bit marks a stored block)
		uint64_t worst = 24 + (uint64_t)(volume + 1) * 4 + isoBytes;
		while((worst >> sink.align) >= 0x80000000ull) {
			sink.align++;
			worst += (uint64_t)volume << sink.align;
		}
		uint8_t h[24] = { 'C', 'I', 'S', 'O' };
		le32(h + 4, 24);
		for(int i = 0; i < 8; i++) h[8 + i] = isoBytes >> (8*i);
		le32(h + 16, SECTOR);
		h[20] = 1;
		h[21] = sink.align;
		fwrite(h, 24, 1, sink.f);
		std::vector<uint8_t> zero((volume + 1) * 4, 0);	// (the index, written at the end)
		fwrite(zero.data(), zero.size(), 1, sink.f);
		sink.pos = 24 + zero.size();
	}

	uint8_t s[SECTOR];
	// system area
	memset(s, 0, SECTOR);
	for(int i = 0; i < 16; i++) sink.put(s);
	// primary volume descriptor
	memset(s, 0, SECTOR);
	s[0] = 1;
	memcpy(s + 1, "CD001", 5);
	s[6] = 1;
	text(s + 8, 32, "PSP GAME");
	text(s + 40, 32, volumeId);
	both32(s + 80, volume);
	both16(s + 120, 1);
	both16(s + 124, 1);
	both16(s + 128, SECTOR);
	both32(s + 132, ptSize);
	le32(s + 140, ptL);
	be32(s + 148, ptM);
	record(s + 156, std::string(1, '\0'), root.lba, root.size, true, date);
	text(s + 190, 128, "");
	text(s + 318, 128, "");
	text(s + 446, 128, "SAPSPCONVERTER");
	text(s + 574, 128, "PSP GAME");
	text(s + 702, 37, "");
	text(s + 739, 37, "");
	text(s + 776, 37, "");
	memcpy(s + 813, ldate, 16);
	memcpy(s + 830, ldate, 16);
	memset(s + 847, '0', 16);
	memcpy(s + 864, ldate, 16);
	s[881] = 1;
	sink.put(s);
	// terminator
	memset(s, 0, SECTOR);
	s[0] = 255;
	memcpy(s + 1, "CD001", 5);
	s[6] = 1;
	sink.put(s);
	// path tables, little then big endian
	for(int big = 0; big < 2; big++){
		std::vector<uint8_t> pt(ptSecs * SECTOR, 0);
		size_t at = 0;
		for(Dir *d : order){
			std::string n = d == &root ? std::string(1, '\0') : d->name;
			uint8_t *p = &pt[at];
			p[0] = n.size();
			if(big){ be32(p + 2, d->lba); be16(p + 6, d->parent->number); }
			else{ le32(p + 2, d->lba); le16(p + 6, d->parent->number); }
			memcpy(p + 8, n.data(), n.size());
			at += 8 + n.size() + (n.size() & 1);
		}
		for(uint32_t i = 0; i < ptSecs; i++) sink.put(&pt[i * SECTOR]);
	}
	// directories
	for(Dir *d : order){
		std::vector<uint8_t> buf(d->size, 0);
		size_t at = 0;
		auto add = [&](const std::string &name, uint32_t l, uint32_t sz, bool dir) {
			size_t n = recordSize(name);
			if(at % SECTOR + n > SECTOR) at = (at / SECTOR + 1) * SECTOR;
			at += record(&buf[at], name, l, sz, dir, date);
		};
		add(std::string(1, '\0'), d->lba, d->size, true);
		add(std::string(1, '\1'), d->parent->lba, d->parent->size, true);
		std::map<std::string, std::pair<Dir*, File*>> all;
		for(auto &kv : d->dirs) all[kv.first] = { kv.second.get(), nullptr };
		for(auto &kv : d->files) all[kv.first] = { nullptr, kv.second };
		for(auto &kv : all){
			if(kv.second.first) add(kv.first, kv.second.first->lba, kv.second.first->size, true);
			else add(kv.first, fileLba[kv.second.second], (uint32_t)kv.second.second->size, false);
		}
		for(uint32_t i = 0; i < d->size / SECTOR; i++) sink.put(&buf[i * SECTOR]);
	}
	// files
	int64_t done = 0;
	std::vector<uint8_t> chunk(1 << 20);
	for(File *f : fileOrder){
		if(listener.cancelled()){ fclose(sink.f); error = "cancelled"; return false; }
		if(f->src.empty()){
			for(int64_t o = 0; o < f->size; o += SECTOR){
				memset(s, 0, SECTOR);
				memcpy(s, &f->data[o], std::min<int64_t>(SECTOR, f->size - o));
				sink.put(s);
			}
			done += f->size;
		}else{
			FILE *in = fs::open(f->src, "rb");
			if(in == nullptr){ fclose(sink.f); error = "can't read " + f->src; return false; }
			int64_t left = f->size;
			while(left > 0){
				size_t want = (size_t)std::min<int64_t>(chunk.size(), left);
				size_t got = fread(chunk.data(), 1, want, in);
				if(got != want){ fclose(in); fclose(sink.f); error = "can't read " + f->src; return false; }
				memset(chunk.data() + got, 0, (SECTOR - got % SECTOR) % SECTOR);
				for(size_t o = 0; o < got; o += SECTOR) sink.put(&chunk[o]);
				left -= got;
				done += got;
				listener.progress(done, totalBytes);
				if(listener.cancelled()){ fclose(in); fclose(sink.f); error = "cancelled"; return false; }
			}
			fclose(in);
		}
		listener.progress(done, totalBytes);
	}
	if(cso && sink.ok){
		while(sink.pos & ((1u << sink.align) - 1)){ fputc(0, sink.f); sink.pos++; }
		sink.index.push_back((uint32_t)(sink.pos >> sink.align));	// (the end of the last block)
		std::vector<uint8_t> idx(sink.index.size() * 4);
		for(size_t i = 0; i < sink.index.size(); i++) le32(&idx[i*4], sink.index[i]);
		fflush(sink.f);
		if(fseek(sink.f, 24, SEEK_SET) != 0 || fwrite(idx.data(), idx.size(), 1, sink.f) != 1)
			sink.ok = false;
	}
	if(fclose(sink.f) != 0) sink.ok = false;
	if(!sink.ok){ error = "can't write " + out + " (is the disk full?)"; return false; }
	return true;
}

}
