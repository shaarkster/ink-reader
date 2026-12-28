// Our own handwriting reader (InkReader.h) with a network small
// enough to write down here: it reads an "o" for each stroke begun, so what
// comes out is known.  The real one is not in the repository.
//
//   test_InkReader <folder>
//
// leaves the network and a word list in the folder, as model.bin and
// words.tsv, for newton-re's host.NewtonWordsBy; the damaged ones are made there too.
#include "InkReader.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

static int failures = 0;
#define EXPECT(cond) do { if (!(cond)) { failures++; fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

static std::string gFolder;

static void
PutLong(std::string& s, uint32_t v)
{
	for (int shift = 24; shift >= 0; shift -= 8)
		s += (char) (v >> shift);
}

static void
PutFloat(std::string& s, float v)
{
	uint32_t bits;
	memcpy(&bits, &v, sizeof(bits));
	PutLong(s, bits);
}

// One way's one cell: its new value is that input's, times `by`, and `byState` works against it; the one before is forgotten
static void
PutCell(std::string& s, int input, float by, float byState)
{
	float weights[44] = {};		// the nine inputs', the state's, the biases; each input, forget, cell, output
	weights[input * 4 + 2] = by;
	weights[36] = byState;
	weights[40] = weights[43] = 20;
	weights[41] = -20;
	for (float v : weights)
		PutFloat(s, v);
}

// Two letters, one layer, one cell each way.  Only the forwards cell does
// anything: it goes by "a stroke starts".  The letter o is likely where that is, no letter elsewhere.
static std::string
TinyModel()
{
	std::string s = "NINK";
	for (uint32_t v : { 1u, 2u, 1u, 1u, 9u })		// version, letters, hidden, layers, inputs
		PutLong(s, v);
	s += "ox";
	PutCell(s, 8, 5, 0);
	for (int i = 0; i < 44; i++)
		PutFloat(s, 0);
	static const float out[] = { 0, 40, 0,  0, 0, 0,  0, -15, -30 };		// from each way's cell, the biases: none, o, x
	for (float v : out)
		PutFloat(s, v);
	return s;
}

// Four letters: "2" for a stroke to the right, "0" for one down, and for one up
// "5" or, a little less likely, "s".  The forwards cell goes by how far right
// a curve ends, the backwards one by how far down.
static std::string
FigureModel()
{
	std::string s = "NINK";
	for (uint32_t v : { 1u, 4u, 1u, 1u, 9u })
		PutLong(s, v);
	s += "20s5";
	PutCell(s, 2, 30, -60);
	PutCell(s, 3, 30, -60);
	static const float out[] = { 0, 60, 0, 0, 0,  0, 0, 60, -60, -60,  0, -30, -30, -30, -29.98f };	// none, 2, 0, s, 5
	for (float v : out)
		PutFloat(s, v);
	return s;
}

static std::string
File(const char* name, const std::string& bytes)
{
	std::string path = gFolder + "/" + name;
	FILE* f = fopen(path.c_str(), "wb");
	EXPECT(f != nullptr && fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size());
	if (f != nullptr)
		fclose(f);
	return path;
}

static bool
ModelLoads(const std::string& bytes)
{
	InkReaderModel* model = LoadInkReaderModel(File("damaged.bin", bytes).c_str());
	FreeInkReaderModel(model);
	return model != nullptr;
}

static bool
WordsLoad(const std::string& bytes)
{
	InkReaderWords* words = LoadInkReaderWords(File("damaged.tsv", bytes).c_str());
	FreeInkReaderWords(words);
	return words != nullptr;
}

// `strokes` upright strokes side by side read ==> the readings, "-" for none
static std::string
Read(const InkReaderModel* model, const char* list, long strokes, double* score = nullptr)
{
	InkReaderWords* words = list != nullptr ? LoadInkReaderWords(File("list.tsv", list).c_str()) : nullptr;
	EXPECT(list == nullptr || words != nullptr);
	std::vector<InkReaderPoint> points;
	std::vector<long> counts;
	for (long s = 0; s < strokes; s++)
	{
		points.push_back({ (float) (s * 5), 0 });
		points.push_back({ (float) (s * 5), 20 });
		counts.push_back(2);
	}
	InkReaderWord out[5];
	long n = ReadInk(model, words, points.data(), counts.data(), strokes, out, 5);
	FreeInkReaderWords(words);
	if (score != nullptr && n > 0)
		*score = out[0].fScore;
	return n > 0 ? out[0].fText : "-";
}

// one piece of ink ==> whether anything was read
static bool
Reads(const InkReaderModel* model, const std::vector<InkReaderPoint>& points, const std::vector<long>& counts)
{
	InkReaderWord out[5];
	return ReadInk(model, nullptr, points.data(), counts.data(), (long) counts.size(), out, 5) > 0;
}

// "x" or whatever, from `strokes` upright strokes, taught `times` times ==> how often it was learnt
static long
Teach(InkReaderModel* model, const char* text, long strokes, long times)
{
	std::vector<InkReaderPoint> points;
	std::vector<long> counts;
	for (long s = 0; s < strokes; s++)
	{
		points.push_back({ (float) (s * 5), 0 });
		points.push_back({ (float) (s * 5), 20 });
		counts.push_back(2);
	}
	long learnt = 0;
	for (long i = 0; i < times; i++)
		learnt += LearnInkWord(model, points.data(), counts.data(), strokes, text);
	return learnt;
}

// Words like the guesses: which are near enough, and their chances against all the ways to write them, added up
static void
TestWordsLike()
{
	const std::string alphabet = "ackorwW";
	const long letters = (long) alphabet.size(), columns = letters + 1, frames = 6;
	std::string bytes = "NINK";
	for (long v : { 1L, letters, 1L, 1L, 9L })
		bytes += { (char) 0, (char) 0, (char) 0, (char) v };
	bytes += alphabet + std::string((size_t) (4 * (2 * 4 * (9 + 1 + 1) + columns * 3)), '\0');
	InkReaderModel* model = LoadInkReaderModel(File("like.bin", bytes).c_str());
	InkReaderWords* words = LoadInkReaderWords(File("like.tsv", "a\nc'k\ncook\t2\nrook\nroo\nwork\t1.5\nworkaroo\nwok\n\t8\n").c_str());
	EXPECT(model != nullptr && words != nullptr);
	if (model == nullptr || words == nullptr)
		return;
	std::vector<float> chances;
	unsigned seed = 7;
	for (long t = 0; t < frames; t++)
	{
		double row[16], all = 0;
		for (long i = 0; i < columns; i++)
			all += row[i] = 1 + (seed = seed * 1103515245 + 12345) / 65536 % 1000;
		for (long i = 0; i < columns; i++)
			chances.push_back((float) log(row[i] / all));
	}
	auto truly = [&](const std::string& word)
	{
		double sum = 0;
		long ways = 1;
		for (long t = 0; t < frames; t++)
			ways *= columns;
		for (long way = 0; way < ways; way++)
		{
			std::string said;
			double chance = 0;
			long last = 0;
			for (long t = 0, rest = way; t < frames; t++, rest /= columns)
			{
				const long i = rest % columns;
				if (i != 0 && i != last && !(last != 0 && tolower(alphabet[(size_t) i - 1]) == tolower(alphabet[(size_t) last - 1])))
					said += (char) tolower(alphabet[(size_t) i - 1]);
				chance += chances[(size_t) (t * columns + i)];
				last = i;
			}
			if (said == word)
				sum += exp(chance);
		}
		return log(sum);
	};
	InkReaderWord out[8];
	const InkReaderHint hints[] = { { "\"Wak,", 0 }, { "cook", 1.25f }, { "zzzzzz", 0 }, { "?", 0 }, { "a", 7 }, { "a", NAN } };
	const long n = WordsLikeInk(model, words, chances.data(), frames, columns, hints, 6, out, 8);
	const struct { const char* fWord; double fBonus, fSlips; } right[] = { { "work", 1.5, 1.5 }, { "wok", 0, 0.5 }, { "a", 0, 2 } };
	EXPECT(n == 3);													// not "cook", a guess itself, "rook", too far, nor "c'k", which cannot be written
	for (const auto& r : right)
	{
		bool found = false;
		for (long i = 0; i < n; i++)
			if (strcmp(out[i].fText, r.fWord) == 0)
				found = fabs(out[i].fScore - (truly(r.fWord) + r.fBonus - r.fSlips)) < 1e-4;
		EXPECT(found);
	}
	for (long i = 1; i < n; i++)
		EXPECT(out[i].fScore <= out[i - 1].fScore);
	// the best of them when there is less room; none without any, or a guess, or time enough to write it
	InkReaderWord two[2];
	EXPECT(WordsLikeInk(model, words, chances.data(), frames, columns, hints, 6, two, 2) == 2 && strcmp(two[0].fText, out[0].fText) == 0 && strcmp(two[1].fText, out[1].fText) == 0);
	EXPECT(WordsLikeInk(model, words, chances.data(), frames, columns, hints, 6, out, 0) == 0);
	EXPECT(WordsLikeInk(model, words, chances.data(), frames, columns, hints, 0, out, 8) == 0);
	EXPECT(WordsLikeInk(model, words, chances.data(), 2, columns, hints + 1, 1, out, 8) == 0);
	// more and longer guesses than there is room for
	const std::string longest(71, 'o'), longer(200, 'o');
	std::vector<InkReaderHint> many(40, { longest.c_str(), 0 });
	many[3].fText = longer.c_str();
	EXPECT(WordsLikeInk(model, words, chances.data(), frames, columns, many.data(), 40, out, 8) == 0);
	FreeInkReaderWords(words);
	FreeInkReaderModel(model);
}


// "205" or "20s", as the last stroke may be either: a decade
static void
TestDecade()
{
	InkReaderModel* model = LoadInkReaderModel(File("figures.bin", FigureModel()).c_str());
	InkReaderWords* words = LoadInkReaderWords(File("figures.tsv", "o\n\t1\n").c_str());
	EXPECT(model != nullptr && words != nullptr);
	if (model == nullptr || words == nullptr)
		return;
	const InkReaderPoint points[] = { {0, 0}, {20, 0}, {30, 0}, {30, 20}, {40, 20}, {40, 0} };
	const long counts[] = { 2, 2, 2 };
	InkReaderWord out[5];
	EXPECT(ReadInk(model, nullptr, points, counts, 3, out, 5) > 0 && strcmp(out[0].fText, "205") == 0);		// as it is written
	EXPECT(ReadInk(model, words, points, counts, 3, out, 5) > 0 && strcmp(out[0].fText, "20s") == 0);
	EXPECT(ReadInk(model, words, points + 2, counts, 2, out, 5) > 0 && strcmp(out[0].fText, "05") == 0);		// "0s" is none
	FreeInkReaderWords(words);
	FreeInkReaderModel(model);
}

static std::string
Bytes(const std::string& path)
{
	std::string s;
	FILE* f = fopen(path.c_str(), "rb");
	for (int c; f != nullptr && (c = fgetc(f)) != EOF; )
		s += (char) c;
	if (f != nullptr)
		fclose(f);
	return s;
}

static void
TestLearning(const std::string& tiny)
{
	const std::string modelPath = File("taught.bin", tiny), path = gFolder + "/hand.bin";
	remove(path.c_str());
	InkReaderModel* model = LoadInkReaderModel(modelPath.c_str());
	InkReaderModel* other = LoadInkReaderModel(modelPath.c_str());
	EXPECT(model != nullptr && other != nullptr);
	const char* both = "o\nx\n\t2\n";
	double was = 0, now = 0, back = 0;
	Read(model, "oo\n\t1\n", 2, &was);

	// what cannot be learnt changes nothing: nothing said, a letter it has not, ink too short for the word
	EXPECT(Teach(model, "", 1, 1) == 0 && Teach(model, "oz", 1, 1) == 0 && Teach(model, std::string(72, 'o').c_str(), 1, 1) == 0);
	EXPECT(Teach(model, std::string(30, 'o').c_str(), 1, 1) == 0 && Teach(model, "o", 0, 1) == 0);
	Read(model, "oo\n\t1\n", 2, &now);
	EXPECT(now == was && InkWordsLearnt(model) == 0);

	// a hand whose upright stroke is an "x": learnt, and forgotten
	EXPECT(Teach(model, "x", 1, 1500) == 1500 && InkWordsLearnt(model) == 1500);
	EXPECT(Read(model, both, 1) == "x");
	// kept in a file, and taken up again by the same network
	EXPECT(!LoadInkWords(other, path.c_str()) && SaveInkWords(model, path.c_str()) && LoadInkWords(other, path.c_str()));
	EXPECT(InkWordsLearnt(other) == 1500 && Read(other, both, 1) == "x");
	EXPECT(SaveInkWords(other, path.c_str()));			// in the old one's place
	EXPECT(!SaveInkWords(model, (gFolder + "/no/such/folder").c_str()));
	ForgetInkWords(model);
	EXPECT(InkWordsLearnt(model) == 0 && Read(model, "oo\n\t1\n", 2, &back) == "oo" && back == was);

	// one from another network, cut short, too long, or with any byte changed: refused, and nothing changed
	std::string s = tiny, one;
	PutFloat(one, 21);
	InkReaderModel* third = LoadInkReaderModel(File("taught.bin", s.replace(26 + 16 * 4, 4, one)).c_str());
	EXPECT(third != nullptr && !LoadInkWords(third, path.c_str()));
	FreeInkReaderModel(third);
	const std::string kept = Bytes(path);
	EXPECT(kept.size() == 28 + 9 * 4 + 8);
	for (size_t n = 0; n < kept.size(); n++)
	{
		EXPECT(!LoadInkWords(model, File("hand.bin", kept.substr(0, n)).c_str()));
		std::string bad = kept;
		bad[n] ^= 0x10;
		EXPECT(!LoadInkWords(model, File("hand.bin", bad).c_str()));
	}
	EXPECT(!LoadInkWords(model, File("hand.bin", kept + "x").c_str()));
	EXPECT(InkWordsLearnt(model) == 0 && Read(model, both, 1) == "o");
	EXPECT(LoadInkWords(model, File("hand.bin", kept).c_str()) && Read(model, both, 1) == "x");

	// taught the opposite again and again, it stays whole and learns that too
	for (int i = 0; i < 200; i++)
		EXPECT(Teach(model, i % 2 == 0 ? "xo" : "ox", 2, 1) == 1);
	EXPECT(Teach(model, "o", 1, 1500) == 1500 && Read(model, both, 1) == "o");
	FreeInkReaderModel(model);
	FreeInkReaderModel(other);
}

int
main(int argc, char** argv)
{
	if (argc < 2)
	{
		fprintf(stderr, "test_InkReader <folder>\n");
		return 2;
	}
	gFolder = argv[1];
	const std::string tiny = TinyModel();
	InkReaderModel* model = LoadInkReaderModel(File("model.bin", tiny).c_str());
	EXPECT(model != nullptr);
	File("words.tsv", "o\t4.5\noo\nooo\n\t3\n");
	EXPECT(LoadInkReaderModel("no/such/file") == nullptr && LoadInkReaderWords("no/such/file") == nullptr);
	if (model == nullptr)
		return 1;

	// read: letter by letter, then by the list
	double score = 0;
	EXPECT(Read(model, nullptr, 1) == "o" && Read(model, nullptr, 3) == "ooo");
	EXPECT(Read(model, "o\noo\n\t2\n", 1) == "o");
	EXPECT(Read(model, "o\noo\n\t2\n", 2, &score) == "oo" && fabs(score) < 0.01);
	EXPECT(Read(model, "o\noo\t2.5\n\t2\n", 2, &score) == "oo" && fabs(score - 2.5) < 0.01);		// a bonus
	EXPECT(Read(model, "o\n\t1\n", 2, &score) == "oo" && fabs(score + 8) < 0.01);					// not listed: 4 a letter

	// ink there is nothing to read in, or too much of it
	EXPECT(!Reads(model, {}, {}));
	EXPECT(!Reads(model, { { 1, 1 } }, { 0 }));
	EXPECT(Reads(model, { { 1, 1 } }, { 0, 1, 0 }));
	EXPECT(Reads(model, { { 5, 5 }, { 5, 5 }, { 5, 5 } }, { 3 }));
	for (float odd : { NAN, INFINITY, -INFINITY })
	{
		EXPECT(!Reads(model, { { 0, 0 }, { odd, 5 }, { 0, 9 } }, { 3 }));
		EXPECT(!Reads(model, { { 0, 0 }, { 5, odd }, { 0, 9 } }, { 3 }));
	}
	EXPECT(!Reads(model, { { 0, 0 }, { 3e38f, 0 }, { -3e38f, 1e-30f } }, { 3 }));
	EXPECT(!Reads(model, std::vector<InkReaderPoint>(5000, { 1, 1 }), std::vector<long>(5000, 1)));
	EXPECT(Reads(model, { { 0, 0 }, { 199, 1 } }, { 2 }) && !Reads(model, { { 0, 0 }, { 201, 1 } }, { 2 }));		// 200 times as long as high
	std::vector<InkReaderPoint> scribble;
	for (int i = 0; i < 300; i++)
		scribble.push_back({ (float) i / 300, (float) (i % 2) });
	EXPECT(!Reads(model, scribble, { 300 }) && Reads(model, scribble, { 150, 150 }));		// a stroke of 299 heights

	// damaged networks: cut short anywhere, too long, a number that is none, odd letters
	for (size_t n = 0; n < tiny.size(); n++)
		EXPECT(!ModelLoads(tiny.substr(0, n)));
	EXPECT(!ModelLoads(tiny + "x"));
	std::string points = tiny.substr(0, tiny.size() - 48 * 4);		// one for points, three numbers each, as before 28 December 2026
	points[23] = 3;
	EXPECT(!ModelLoads(points));
	for (size_t at = 26; at < tiny.size(); at += 4)
	{
		std::string s = tiny, bad;
		PutFloat(bad, at % 8 == 2 ? NAN : INFINITY);
		EXPECT(!ModelLoads(s.replace(at, 4, bad)));
	}
	for (char letter : { '\0', '\n', '\x80', 'x' })
	{
		std::string s = tiny;
		s[24] = letter;
		EXPECT(!ModelLoads(s));
	}
	// numbers too big to multiply: loaded, and nothing is read
	std::string big = tiny, huge;
	PutFloat(huge, 3e38f);
	for (size_t at = 26; at < big.size(); at += 4)
		big.replace(at, 4, huge);
	InkReaderModel* bigModel = LoadInkReaderModel(File("damaged.bin", big).c_str());
	EXPECT(bigModel != nullptr && Read(bigModel, "o\n\t1\n", 2) == "-");
	FreeInkReaderModel(bigModel);

	// damaged lists: cut short anywhere, or with anything else in them
	const std::string list = "o\t4.5\noo\nooo\t-1\n\t3\n";
	EXPECT(WordsLoad(list));
	for (size_t n = 0; n < list.size(); n++)
		EXPECT(!WordsLoad(list.substr(0, n)));
	for (const char* bad : { "\t0\n", "o\n\t2\n", "o\noo\n\t1\n", "o\n\t1\noo\n", "o\tnan\n\t1\n", "o\tinf\n\t1\n", "o\t1e300\n\t1\n",
							 "o\tx\n\t1\n", "o\t1x\n\t1\n", "o\t\n\t1\n", "O\n\t1\n", "\xf6\n\t1\n", "o\n\n\t1\n" })
		EXPECT(!WordsLoad(bad));
	EXPECT(!WordsLoad(std::string("o\0\n\t1\n", 6)));
	EXPECT(WordsLoad(std::string(67, 'o') + "\n\t1\n"));
	EXPECT(!WordsLoad(std::string(68, 'o') + "\n\t1\n") && !WordsLoad(std::string(5000, 'o') + "\n\t1\n"));

	TestDecade();
	TestWordsLike();
	TestLearning(tiny);
	FreeInkReaderModel(model);
	printf(failures == 0 ? "test_InkReader: all passed\n" : "test_InkReader: FAILED\n");
	return failures != 0;
}
