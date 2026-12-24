// The small ink reader (SmallReader.h) with a network small enough to write down here: it reads an "o" for each stroke begun, as
// full/test_InkReader.cpp's does.  Then damaged networks and lists: refused, or read without going wrong (to be run with the
// compiler's checks on: run_tests.py).
//
//   test_SmallReader [folder]		leaves the network there, as small-model.bin
#include "WordLists.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

// the reader once more, tidying what it remembers of the words at each move: it must read the same
#define TIDY_AT			100000
#define OpenWhole		OpenWhole2
#define OpenSmallWords	OpenSmallWords2
#define NextPlaces		NextPlaces2
#define WholeMoves		WholeMoves2
#define SmallRoom		SmallRoom2
#define ReadSmall		ReadSmall2
#include "SmallReader.cpp"
#undef OpenWhole
#undef OpenSmallWords
#undef NextPlaces
#undef WholeMoves
#undef SmallRoom
#undef ReadSmall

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

static bool		Opens(const Bytes& b)		{ WholeNetwork n; return OpenWhole(&n, b.data(), b.size()); }

// ==> the likeliest reading, "-" for none, "refused" when the network is
static std::string
Read(const Bytes& network, const SmallWords& words, const std::vector<WholePoint>& points, const std::vector<long>& counts, double* score = nullptr)
{
	WholeNetwork net;
	if (!OpenWhole(&net, network.data(), network.size()))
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
	WholeWord again[5];
	memset(memory, 0x5a, room);
	bool same = ReadSmall2(&net, &words, moves.data(), n, memory, again, 5) == found;
	for (long i = 0; same && i < found; i++)
		same = out[i].fScore == again[i].fScore && strcmp(out[i].fText, again[i].fText) == 0;
	EXPECT(same);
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
Upright(const Bytes& network, const SmallWords& words, int strokes, double* score = nullptr)		// so many upright strokes side by side
{
	std::vector<WholePoint> points;
	for (int s = 0; s < strokes; s++)
		points.push_back({ s * 40, 0 }), points.push_back({ s * 40, 160 });
	return Read(network, words, points, std::vector<long>((size_t) strokes, 2), score);
}

static Bytes
With(Bytes b, size_t at, int32_t v)
{
	for (int i = 0; i < 4; i++)
		b[at + (size_t) i] = (uint8_t) ((uint32_t) v >> (24 - 8 * i));
	return b;
}

// ==> how common the word is by the lists, 0 for none
static int
Common(const SmallWords& words, const std::string& w)
{
	uint32_t places[2][kMostPlaces];
	long count = 0;
	int common = 0;
	for (size_t i = 0; i < w.size(); i++)
	{
		count = NextPlaces(&words, i == 0 ? nullptr : places[i & 1], count, w[i], places[~i & 1], &common);
		EXPECT(count >= 0 && count <= kMostPlaces);
		if (count == 0)
			return i + 1 == w.size() ? common : 0;
	}
	return common;
}

static void
TestLists()
{
	// lists long enough for every way of writing where the next letter is; capitals in some
	std::map<std::string, int> in[kWordLists], small;
	srand(2);
	for (int i = 0; i < 100000; i++)
	{
		std::string w, s;
		for (int n = 1 + rand() % 7; n > 0; n--)
		{
			const char c = (char) ('a' + rand() % 5);
			s += c;
			w += w.empty() && rand() % 3 == 0 ? (char) (c - 32) : c;
		}
		const int list = rand() % kWordLists, common = list == 2 ? 1 + rand() % 3 : 0;
		if (!in[list].emplace(w, common).second)
			continue;
		int& most = small[s];
		most = most > 1 + common ? most : 1 + common;
	}
	const WordLists made(in[0], in[1], in[2]);
	bool far = false;
	for (size_t i = 2; i < made.fBytes[0].size() && !far; i++)
		far = made.fBytes[0][i] == 'a' && made.fBytes[0][i + 1] >> 6 == 3;
	EXPECT(far);
	int listed = 0;
	for (long n = 0; n < 5 * 5 * 5 * 5 * 5 * 5; n++)
	{
		std::string w;
		for (long k = n; k > 0; k /= 6)
			w += (char) ('a' + k % 6);
		const auto is = small.find(w);
		EXPECT(Common(made.fWords, w) == (is == small.end() ? 0 : is->second));
		listed += is != small.end();
	}
	EXPECT(listed > 500);
	for (const auto& w : small)
		EXPECT(Common(made.fWords, w.first) == w.second);
	const WordLists none({}, {}, {});
	EXPECT(Common(none.fWords, "a") == 0);

	// another ROM: nothing where the lists should be; the right sizes and kinds, and other words
	Bytes rom(kRomNeeded, 0);
	SmallWords words;
	EXPECT(!OpenSmallWords(&words, rom.data()));
	const struct { size_t fAt; int32_t fSize; uint8_t fKind; } heads[] = { { 0x0069943c, 387360, 7 }, { 0x006f7d60, 68280, 7 }, { 0x0070ac74, 5541, 0x17 } };
	for (const auto& h : heads)
		rom = With(rom, h.fAt, h.fSize), rom[h.fAt + 4] = 'a', rom[h.fAt + 5] = h.fKind;
	EXPECT(!OpenSmallWords(&words, rom.data()));
}

// A list of one's own, as text
static void
TestText()
{
	std::map<std::string, int> listed, frequent;
	const char* why = nullptr;
	EXPECT(WordsOfText("a\t0.0\nthe\t4.5\nto\t1.5\n.com\nabout newton\t0\n\t5\n", &listed, &frequent, &why) == 0);
	const WordLists own(listed, {}, frequent);
	EXPECT(Common(own.fWords, "a") == 1 && Common(own.fWords, "the") == 4 && Common(own.fWords, "to") == 2 && Common(own.fWords, ".com") == 1);
	EXPECT(Common(own.fWords, "about newton") == 1 && Common(own.fWords, "th") == 0 && Common(own.fWords, "about") == 0);
	const std::string longest(67, 'x');
	const struct { std::string fText; long fLine; } texts[] = {
		{ longest + "\n\t1\n", 0 }, { longest + "x\n\t1\n", 1 }, { "", 1 }, { "a\n", 2 }, { "a", 1 }, { "a\n\t1", 2 }, { "a\n\t2\n", 2 }, { "\t0\n", 1 },
		{ "a\n\n", 2 }, { "a\n\t1\nb\n", 3 }, { "a\nA\n\t2\n", 2 }, { "caf\xe9\n\t1\n", 1 }, { "a\r\n\t1\r\n", 1 }, { "a\na\t3\n\t2\n", 2 },
		{ "a\t2\n\t1\n", 1 }, { "a\t-1.5\n\t1\n", 1 }, { "a\t6\n\t1\n", 1 }, { "a\tnan\n\t1\n", 1 }, { "a\t\n\t1\n", 1 }, { "a\t3x\n\t1\n", 1 } };
	for (const auto& t : texts)
	{
		std::map<std::string, int> some, more;
		EXPECT(WordsOfText(t.fText, &some, &more, &why) == t.fLine);
	}
}

// More beginnings of words than there is room for at once: each stroke is as likely an o as an x, and any 60 of them are a word.
static void
TestFull()
{
	Bytes net = TinyNetwork();
	net[net.size() - 28] = 40;			// (x's weight and what is added: as o's)
	net = With(net, net.size() - 4, -15 * 65536);
	for (int sizes = 1; sizes <= 2; sizes++)			// with capitals too: more places in the lists for each beginning
	{
		Bytes tree = { 'a', 7 };
		const int letters = 2 * sizes;
		for (int level = 0; level < 60; level++)
			for (int i = 0; i < letters; i++)
			{
				const bool last = i + 1 == letters;		// (what follows a letter begins with a q, which leads on to the next level)
				tree.push_back((uint8_t) "oxOX"[i]), tree.push_back((uint8_t) (last ? 0x10 : 0x52));
				tree.push_back('q'), tree.push_back((uint8_t) (level == 59 ? 0x20 : 0x60 | 4 * (letters - 1 - i)));
			}
		const SmallWords words = { { tree.data(), tree.data(), tree.data() } };
		EXPECT(Common(words, "oxxo") == 1 && Common(words, std::string(60, 'x')) == 1 && Common(words, std::string(61, 'x')) == 0);
		double score = 0;
		for (int strokes : { 3, 20, 40, 60 })
			EXPECT(Upright(net, words, strokes, &score).size() == (size_t) strokes && fabs(score + strokes * .6931) < .1);
		EXPECT(Upright(net, words, 66) != "refused");
	}
}

int
main(int argc, char** argv)
{
	const Bytes net = TinyNetwork();
	const WordLists made({ { "Oo", 0 }, { "ooo", 0 } }, { { "o", 0 } }, { { "o", 3 } });		// "o" is frequent: a bonus of 4.5
	const SmallWords& list = made.fWords;
	if (argc > 1)
	{
		FILE* f = fopen((std::string(argv[1]) + "/small-model.bin").c_str(), "wb");
		EXPECT(f != nullptr && fwrite(net.data(), 1, net.size(), f) == net.size());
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
	Bytes bad = net;
	bad.push_back(0);
	EXPECT(!Opens(bad));
	bad = net;
	bad[26] = 81;
	EXPECT(!Opens(bad));
	// numbers that run over: whatever is read, nothing goes wrong
	for (int gate = 0; gate < 4; gate++)
		for (int32_t v : { INT32_MIN, INT32_MIN + 1, INT32_MAX })
			EXPECT(Upright(With(net, (size_t) (kFirstBias + 4 * gate), v), list, 2) != "refused");
	std::map<std::string, int> every;			// (each way of writing o and x: more beginnings than there is room for)
	for (int n = 1; n <= 10; n++)
		for (int bits = 0; bits < 1 << n; bits++)
		{
			std::string w;
			for (int i = 0; i < n; i++)
				w += (bits >> i & 1) != 0 ? 'x' : 'o';
			every[w] = 1 + bits % 3;
		}
	const WordLists many(every, every, every);
	srand(1);
	int read = 0;
	for (int i = 0; i < 20000; i++)
	{
		Bytes n = net;
		for (int k = rand() % 6; k >= 0; k--)
			n[24 + (size_t) rand() % (n.size() - 24)] = (uint8_t) (rand() % 3 == 0 ? 0x80 : rand());
		read += Upright(n, i % 2 == 0 ? list : many.fWords, 1 + i % (i % 2 == 0 ? 4 : 12)) != "refused";
	}
	EXPECT(read > 1000);
	TestLists();
	TestFull();
	TestText();

	printf(failures == 0 ? "test_SmallReader: all passed\n" : "test_SmallReader: FAILED\n");
	return failures != 0;
}
