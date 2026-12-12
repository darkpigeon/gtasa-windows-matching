#include "deflate.h"

#include <string.h>
#include <algorithm>

namespace deflate {

namespace {

// length codes 257..285: base length and extra bits
const uint16_t lenBase[29] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
	35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
const uint8_t lenExtra[29] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
	3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
// distance codes 0..29
const uint16_t distBase[30] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
	257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
const uint8_t distExtra[30] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
	7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };
// the order the code length code lengths are sent in
const uint8_t clOrder[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };

struct Token {
	uint16_t len;	// 0: a literal
	uint16_t val;	// the literal, or the distance
};

int
lenCode(int len)
{
	int c = 0;
	while(c < 28 && lenBase[c+1] <= len)
		c++;
	return c;
}

int
distCode(int dist)
{
	int c = 0;
	while(c < 29 && distBase[c+1] <= dist)
		c++;
	return c;
}

// LZ77: hash chains over 3 bytes, the longest match within maxChain
// tries, one step of lazy matching
void
lz77(const uint8_t *in, int n, std::vector<Token> &out)
{
	enum { HASH = 1 << 12, MAXCHAIN = 256, MAXLEN = 258, WINDOW = 32768 };
	std::vector<int32_t> head(HASH, -1), prev(n, -1);
	auto hash = [&](int i) { return ((in[i] << 8) ^ (in[i+1] << 4) ^ in[i+2]) & (HASH - 1); };
	auto insert = [&](int i) {
		if(i + 2 < n){
			int h = hash(i);
			prev[i] = head[h];
			head[h] = i;
		}
	};
	auto longest = [&](int i, int &dist) {
		int best = 0;
		if(i + 2 >= n) return 0;
		int max = std::min<int>(MAXLEN, n - i);
		int chain = MAXCHAIN;
		for(int j = head[hash(i)]; j >= 0 && i - j <= WINDOW && chain-- > 0; j = prev[j]){
			if(in[j + best] != in[i + best]) continue;
			int l = 0;
			while(l < max && in[j + l] == in[i + l]) l++;
			if(l > best){
				best = l;
				dist = i - j;
				if(l == max) break;
			}
		}
		return best >= 3 ? best : 0;
	};
	int i = 0;
	while(i < n){
		int d1 = 0, l1 = longest(i, d1);
		if(l1 && l1 < 32 && i + 1 < n){
			insert(i);
			int d2 = 0, l2 = longest(i + 1, d2);
			if(l2 > l1){
				out.push_back({ 0, in[i] });
				i++;
				l1 = l2;
				d1 = d2;
			}else{
				// (i is in the chains already)
				out.push_back({ (uint16_t)l1, (uint16_t)d1 });
				for(int k = 1; k < l1; k++) insert(i + k);
				i += l1;
				continue;
			}
		}
		if(l1){
			out.push_back({ (uint16_t)l1, (uint16_t)d1 });
			for(int k = 0; k < l1; k++) insert(i + k);
			i += l1;
		}else{
			out.push_back({ 0, in[i] });
			insert(i);
			i++;
		}
	}
}

struct BitWriter {
	std::vector<uint8_t> &out;
	uint32_t acc = 0;
	int bits = 0;
	explicit BitWriter(std::vector<uint8_t> &o) : out(o) {}
	void put(uint32_t v, int n) {	// n <= 16, LSB first
		acc |= v << bits;
		bits += n;
		while(bits >= 8){
			out.push_back(acc & 0xFF);
			acc >>= 8;
			bits -= 8;
		}
	}
	void flush() {
		if(bits > 0) out.push_back(acc & 0xFF);
		acc = 0;
		bits = 0;
	}
};

// Huffman code lengths of at most maxBits for these frequencies; every
// tree gets at least two codes (an inflater may refuse a code with one)
void
huffLengths(const std::vector<uint32_t> &freq, int maxBits, std::vector<uint8_t> &len)
{
	int n = freq.size();
	len.assign(n, 0);
	std::vector<int> used;
	for(int i = 0; i < n; i++)
		if(freq[i]) used.push_back(i);
	std::vector<uint32_t> f = freq;
	for(int i = 0; used.size() < 2 && i < n; i++)
		if(f[i] == 0){ f[i] = 1; used.push_back(i); }
	std::sort(used.begin(), used.end());
	// Huffman's algorithm on the used symbols (nodes: leaves, then inner)
	int m = used.size();
	std::vector<uint64_t> w(2*m);
	std::vector<int> parent(2*m, -1);
	std::vector<int> heap;
	for(int i = 0; i < m; i++){ w[i] = f[used[i]]; heap.push_back(i); }
	auto cmp = [&](int a, int b) { return w[a] != w[b] ? w[a] > w[b] : a > b; };
	std::make_heap(heap.begin(), heap.end(), cmp);
	int next = m;
	while(heap.size() > 1){
		std::pop_heap(heap.begin(), heap.end(), cmp); int a = heap.back(); heap.pop_back();
		std::pop_heap(heap.begin(), heap.end(), cmp); int b = heap.back(); heap.pop_back();
		w[next] = w[a] + w[b];
		parent[a] = parent[b] = next;
		heap.push_back(next);
		std::push_heap(heap.begin(), heap.end(), cmp);
		next++;
	}
	std::vector<int> depth(next, 0);
	for(int i = next - 2; i >= 0; i--)
		depth[i] = depth[parent[i]] + 1;
	// at most maxBits (JPEG annex K.3): count the codes of each length,
	// move the too long ones up, then give the shortest lengths to the most
	// frequent symbols
	std::vector<int> count(64, 0);
	int longestLen = 0;
	for(int i = 0; i < m; i++){
		count[depth[i]]++;
		longestLen = std::max(longestLen, depth[i]);
	}
	for(int i = longestLen; i > maxBits; i--)
		while(count[i] > 0){
			int j = i - 2;
			while(count[j] == 0) j--;
			count[i] -= 2;
			count[i-1]++;
			count[j+1] += 2;
			count[j]--;
		}
	std::vector<int> order(m);
	for(int i = 0; i < m; i++) order[i] = i;
	std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return f[used[a]] > f[used[b]]; });
	int k = 0;
	for(int l = 1; l <= maxBits; l++)
		for(int c = 0; c < count[l]; c++)
			len[used[order[k++]]] = l;
}

// canonical codes, bit-reversed for the LSB-first stream
void
huffCodes(const std::vector<uint8_t> &len, std::vector<uint16_t> &code)
{
	int n = len.size();
	code.assign(n, 0);
	int blCount[16] = { 0 }, nextCode[16] = { 0 };
	for(int i = 0; i < n; i++) if(len[i]) blCount[len[i]]++;
	int c = 0;
	for(int b = 1; b < 16; b++){
		c = (c + blCount[b-1]) << 1;
		nextCode[b] = c;
	}
	for(int i = 0; i < n; i++){
		int l = len[i];
		if(l == 0) continue;
		int v = nextCode[l]++, r = 0;
		for(int b = 0; b < l; b++) r |= ((v >> b) & 1) << (l - 1 - b);
		code[i] = r;
	}
}

void
putTokens(BitWriter &bw, const std::vector<Token> &toks,
	const std::vector<uint8_t> &ll, const std::vector<uint16_t> &lc,
	const std::vector<uint8_t> &dl, const std::vector<uint16_t> &dc)
{
	for(const Token &t : toks){
		if(t.len == 0){
			bw.put(lc[t.val], ll[t.val]);
			continue;
		}
		int c = lenCode(t.len);
		bw.put(lc[257 + c], ll[257 + c]);
		if(lenExtra[c]) bw.put(t.len - lenBase[c], lenExtra[c]);
		int d = distCode(t.val);
		bw.put(dc[d], dl[d]);
		if(distExtra[d]) bw.put(t.val - distBase[d], distExtra[d]);
	}
	bw.put(lc[256], ll[256]);
}

void
encodeFixed(const std::vector<Token> &toks, std::vector<uint8_t> &out)
{
	std::vector<uint8_t> ll(288), dl(30, 5);
	for(int i = 0; i < 288; i++)
		ll[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
	std::vector<uint16_t> lc, dc;
	huffCodes(ll, lc);
	huffCodes(dl, dc);
	BitWriter bw(out);
	bw.put(1, 1);	// final
	bw.put(1, 2);	// fixed codes
	putTokens(bw, toks, ll, lc, dl, dc);
	bw.flush();
}

void
encodeDynamic(const std::vector<Token> &toks, std::vector<uint8_t> &out)
{
	std::vector<uint32_t> lf(286, 0), df(30, 0);
	for(const Token &t : toks){
		if(t.len == 0) lf[t.val]++;
		else{
			lf[257 + lenCode(t.len)]++;
			df[distCode(t.val)]++;
		}
	}
	lf[256]++;
	std::vector<uint8_t> ll, dl;
	huffLengths(lf, 15, ll);
	huffLengths(df, 15, dl);
	int hlit = 286, hdist = 30;
	while(hlit > 257 && ll[hlit-1] == 0) hlit--;
	while(hdist > 1 && dl[hdist-1] == 0) hdist--;
	// the code lengths, run-length coded (16: the last one again 3-6 times,
	// 17: 3-10 zeros, 18: 11-138 zeros)
	std::vector<uint8_t> all(ll.begin(), ll.begin() + hlit);
	all.insert(all.end(), dl.begin(), dl.begin() + hdist);
	struct Rl { uint8_t sym, extra, bits; };
	std::vector<Rl> rl;
	for(size_t i = 0; i < all.size();){
		uint8_t v = all[i];
		size_t run = 1;
		while(i + run < all.size() && all[i + run] == v) run++;
		size_t left = run;
		if(v == 0){
			while(left >= 11){ size_t r = std::min<size_t>(left, 138); rl.push_back({ 18, (uint8_t)(r - 11), 7 }); left -= r; }
			if(left >= 3){ rl.push_back({ 17, (uint8_t)(left - 3), 3 }); left = 0; }
			while(left--) rl.push_back({ 0, 0, 0 });
		}else{
			rl.push_back({ v, 0, 0 });
			left--;
			while(left >= 3){ size_t r = std::min<size_t>(left, 6); rl.push_back({ 16, (uint8_t)(r - 3), 2 }); left -= r; }
			while(left--) rl.push_back({ v, 0, 0 });
		}
		i += run;
	}
	std::vector<uint32_t> cf(19, 0);
	for(const Rl &r : rl) cf[r.sym]++;
	std::vector<uint8_t> cl;
	huffLengths(cf, 7, cl);
	std::vector<uint16_t> cc, lc, dc;
	huffCodes(cl, cc);
	huffCodes(ll, lc);
	huffCodes(dl, dc);
	int hclen = 19;
	while(hclen > 4 && cl[clOrder[hclen-1]] == 0) hclen--;
	BitWriter bw(out);
	bw.put(1, 1);	// final
	bw.put(2, 2);	// dynamic codes
	bw.put(hlit - 257, 5);
	bw.put(hdist - 1, 5);
	bw.put(hclen - 4, 4);
	for(int i = 0; i < hclen; i++)
		bw.put(cl[clOrder[i]], 3);
	for(const Rl &r : rl){
		bw.put(cc[r.sym], cl[r.sym]);
		if(r.bits) bw.put(r.extra, r.bits);
	}
	putTokens(bw, toks, ll, lc, dl, dc);
	bw.flush();
}

}

bool
compress(const uint8_t *in, size_t n, std::vector<uint8_t> &out)
{
	out.clear();
	std::vector<Token> toks;
	toks.reserve(n);
	lz77(in, (int)n, toks);
	std::vector<uint8_t> fixed, dynamic;
	encodeFixed(toks, fixed);
	encodeDynamic(toks, dynamic);
	out.swap(dynamic.size() < fixed.size() ? dynamic : fixed);
	return out.size() < n;
}

}
