// The small ink reader (SmallReader.h) with a network small enough to write down here: it reads an "o" for each stroke begun, as
// full/test_InkReader.cpp's does.  Then damaged networks and lists: refused, or read without going wrong (to be run with the
// compiler's checks on: run_tests.py).
//
//   test_SmallReader [folder]		leaves the network and its list there, as small-model.bin and small-words.bin
#include "SmallReader.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

static int failures = 0;
#define EXPECT(cond) do { if (!(cond)) { failures++; fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)
typedef std::vector<uint8_t> Bytes;

static void
PutLong(Bytes& b, int32_t v)
{
	for (int shift = 24; shift >= 0; shift -= 8)
		b.push_back((uint8_t) ((uint32_t) v >> shift));
}

static Bytes
Head(const char* kind, std::initializer_list<int32_t> longs)
{
	Bytes b(kind, kind + 4);
	for (int32_t v : longs)
		PutLong(b, v);
	return b;
}

// Two letters, one layer, one cell each way.  Only the forwards cell does anything: its new value is the "a stroke starts" input's
const int kFirstBias = 26 + 8 + 2 * 16;			// (the forwards way's: input, forget, cell, output)
static Bytes
TinyNetwork()
{
	Bytes b = Head("NINK", { 3, 2, 1, 1, 3 });			// version, letters, hidden, layers, inputs
	b.push_back('o'), b.push_back('x');
	const int kNone = 40, kThird = 49;					// four weights: 0 0 0 0; 0 0 1 0
	const int32_t one = 65536;
	for (int c : { kNone, kNone, kThird, kNone, kNone, kNone, kNone, kNone })
		b.push_back((uint8_t) c);
	for (int32_t v : { 0, 0, 5 * one, 0,  0, 0, 0, 0,  20 * one, -20 * one, 0, 20 * one })
		PutLong(b, v);
	b.insert(b.end(), 8, (uint8_t) kNone);
	for (int i = 0; i < 12; i++)
		PutLong(b, 0);
	for (int w : { 0, 40, 0,  0, 0, 0 })				// from each way's cell to none, o, x
		b.push_back((uint8_t) w);
	for (int32_t v : { 256 * one, 256 * one, 256 * one,  0, -15 * one, -30 * one })
		PutLong(b, v);
	return b;
}

// "o" (a bonus of 4.5), "oo", "ooo"
static Bytes
TinyWords()
{
	Bytes b = Head("NINW", { 1, 3, 4, 0, 294912, 0 });
	for (int i = 3; i < 16; i++)
		PutLong(b, 0);
	const int32_t o = 'o' << 25 | 1 << 24;
	for (int32_t v : { 1 << 24 | 1, o | 1 << 20 | 2, o | 2 << 20 | 3, o | 2 << 20 })
		PutLong(b, v);
	return b;
}

static bool		Opens(const Bytes& b)		{ WholeNetwork n; return OpenWhole(&n, b.data(), b.size()); }
static bool		WordsOpen(const Bytes& b)	{ SmallWords w; return OpenSmallWords(&w, b.data(), b.size()); }

// ==> the likeliest reading, "-" for none, "refused" when the network or the list is
static std::string
Read(const Bytes& network, const Bytes& list, const std::vector<WholePoint>& points, const std::vector<long>& counts, double* score = nullptr)
{
	WholeNetwork net;
	SmallWords words;
	if (!OpenWhole(&net, network.data(), network.size()) || !OpenSmallWords(&words, list.data(), list.size()))
		return "refused";
	const long strokes = (long) counts.size(), n = WholeMoves(points.data(), counts.data(), strokes, nullptr, 4000);
	if (n < 1)
		return "-";
	std::vector<int32_t> moves((size_t) n * 3);
	EXPECT(WholeMoves(points.data(), counts.data(), strokes, moves.data(), n) == n);
	const size_t room = SmallRoom(&net, n), kGuard = 4096;		// (what lies after what it asked for must stay as it is)
	uint8_t* memory = (uint8_t*) malloc(room + kGuard);
	memset(memory + room, 0xa5, kGuard);
	WholeWord out[5];
	const long found = ReadSmall(&net, &words, moves.data(), n, memory, out, 5);
	size_t kept = 0;
	while (kept < kGuard && memory[room + kept] == 0xa5)
		kept++;
	EXPECT(kept == kGuard);
	free(memory);
	if (found > 0 && score != nullptr)
		*score = out[0].fScore / 65536.;
	return found > 0 ? out[0].fText : "-";
}

static std::string
Upright(const Bytes& network, const Bytes& list, int strokes, double* score = nullptr)		// so many upright strokes side by side
{
	std::vector<WholePoint> points;
	for (int s = 0; s < strokes; s++)
		points.push_back({ s * 40, 0 }), points.push_back({ s * 40, 160 });
	return Read(network, list, points, std::vector<long>((size_t) strokes, 2), score);
}

static Bytes
With(Bytes b, size_t at, int32_t v)
{
	for (int i = 0; i < 4; i++)
		b[at + (size_t) i] = (uint8_t) ((uint32_t) v >> (24 - 8 * i));
	return b;
}

int
main(int argc, char** argv)
{
	const Bytes net = TinyNetwork(), list = TinyWords();
	if (argc > 1)
		for (int i = 0; i < 2; i++)
		{
			const Bytes& b = i == 0 ? net : list;
			FILE* f = fopen((std::string(argv[1]) + (i == 0 ? "/small-model.bin" : "/small-words.bin")).c_str(), "wb");
			EXPECT(f != nullptr && fwrite(b.data(), 1, b.size(), f) == b.size());
			if (f != nullptr)
				fclose(f);
		}

	// read by the list: a bonus, none, and what is not listed (4 a letter)
	double score = 0;
	EXPECT(Upright(net, list, 1, &score) == "o" && fabs(score - 4.5) < 0.05);
	EXPECT(Upright(net, list, 2, &score) == "oo" && fabs(score) < 0.05);
	EXPECT(Upright(net, list, 3, &score) == "ooo" && fabs(score) < 0.05);
	EXPECT(Upright(net, list, 5, &score) == "ooooo" && fabs(score + 20) < 0.05);

	// ink there is nothing to read in, or too much of it
	EXPECT(Read(net, list, {}, {}) == "-");
	EXPECT(Read(net, list, { { 1, 1 } }, { 0 }) == "-");
	EXPECT(Read(net, list, { { 1, 1 } }, { 0, 1, 0 }) == "o");
	EXPECT(Read(net, list, { { 5, 5 }, { 5, 5 }, { 5, 5 } }, { 3 }) == "o");
	EXPECT(Read(net, list, std::vector<WholePoint>(5000, { 1, 1 }), std::vector<long>(5000, 1)) == "-");
	EXPECT(Read(net, list, { { INT32_MIN, 0 }, { INT32_MAX, 9 } }, { 2 }) == "-");
	EXPECT(Read(net, list, { { 0, INT32_MIN }, { 0, INT32_MAX } }, { 2 }) == "-");
	EXPECT(Read(net, list, { { INT32_MAX, INT32_MIN }, { INT32_MAX, INT32_MIN + (1 << 30) } }, { 2 }) == "o");

	// damaged: cut short anywhere, too long, no weights
	for (size_t n = 0; n < net.size(); n++)
		EXPECT(!Opens(Bytes(net.begin(), net.begin() + (long) n)));
	for (size_t n = 0; n < list.size(); n++)
		EXPECT(!WordsOpen(Bytes(list.begin(), list.begin() + (long) n)));
	Bytes bad = net;
	bad.push_back(0);
	EXPECT(!Opens(bad));
	bad = net;
	bad[26] = 81;
	EXPECT(!Opens(bad));
	EXPECT(!WordsOpen(With(list, 84, 'o' << 25 | 1 << 24 | 4)));		// a place past the end
	EXPECT(!WordsOpen(With(list, 92, 'o' << 25 | 2 << 20)));			// the last place has no end
	EXPECT(!WordsOpen(With(list, 20, 101 * 65536)));
	// numbers that run over: whatever is read, nothing goes wrong
	for (int gate = 0; gate < 4; gate++)
		for (int32_t v : { INT32_MIN, INT32_MIN + 1, INT32_MAX })
			EXPECT(Upright(With(net, (size_t) (kFirstBias + 4 * gate), v), list, 2) != "refused");
	srand(1);
	int read = 0;
	for (int i = 0; i < 20000; i++)
	{
		Bytes n = net, w = list;
		for (int k = rand() % 6; k >= 0; k--)
		{
			Bytes& b = rand() % 4 != 0 ? n : w;
			const size_t from = &b == &n ? 24 : 16;
			b[from + (size_t) rand() % (b.size() - from)] = (uint8_t) (rand() % 3 == 0 ? 0x80 : rand());
		}
		read += Upright(n, w, 1 + i % 4) != "refused";
	}
	EXPECT(read > 1000);

	printf(failures == 0 ? "test_SmallReader: all passed\n" : "test_SmallReader: FAILED\n");
	return failures != 0;
}
