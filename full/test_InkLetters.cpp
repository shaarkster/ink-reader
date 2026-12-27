// A writer's own letters (InkLetters.h): made-up ones, kept, compared, and damaged files refused.
//
//   test_InkLetters <folder>
#include "InkLetters.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#if defined(__unix__) || defined(__APPLE__)
#include <sys/stat.h>
#endif

static int failures = 0;
#define EXPECT(cond) do { if (!(cond)) { failures++; fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

struct Ink { std::vector<InkReaderPoint> fPoints; std::vector<long> fCounts; };

static bool
Set(InkLetters* letters, char c, long copy, const Ink& ink)
{
	return SetInkLetter(letters, c, copy, ink.fPoints.data(), ink.fCounts.data(), (long) ink.fCounts.size());
}

// Part of a ring, from one angle to another: all of it an o, open above a u, open at the right a c
static Ink
Ring(double from, double to, double size = 10, double x = 0, double y = 0)
{
	Ink ink;
	for (int i = 0; i <= 40; i++)
	{
		const double a = (from + (to - from) * i / 40) * 3.14159265 / 180;
		ink.fPoints.push_back({ (float) (x + size * cos(a)), (float) (y + size * sin(a)) });
	}
	ink.fCounts.push_back((long) ink.fPoints.size());
	return ink;
}

static double
Far(const InkLetters* letters, const Ink& ink, const char* text)
{
	InkShape* shape = NewInkShape(ink.fPoints.data(), ink.fCounts.data(), (long) ink.fCounts.size());
	const double far = InkLettersDistance(letters, shape, text);
	FreeInkShape(shape);
	return far;
}

static std::string
Bytes(const std::string& path)
{
	std::string s;
	if (FILE* f = fopen(path.c_str(), "rb"))
	{
		for (int c; (c = fgetc(f)) != EOF; )
			s += (char) c;
		fclose(f);
	}
	return s;
}

static bool
Loads(const std::string& path, const std::string& bytes)
{
	if (FILE* f = fopen(path.c_str(), "wb"))
	{
		fwrite(bytes.data(), 1, bytes.size(), f);
		fclose(f);
	}
	InkLetters* letters = LoadInkLetters(path.c_str());
	FreeInkLetters(letters);
	return letters != nullptr;
}

// The file's sum put right again (FNV-1a), so that what is wrong inside is met
static std::string
Summed(std::string s)
{
	uint64_t sum = 0xcbf29ce484222325u;
	for (size_t i = 0; i < s.size() - 8; i++)
		sum = (sum ^ (unsigned char) s[i]) * 0x100000001b3u;
	for (int i = 0; i < 8; i++)
		s[s.size() - 8 + (size_t) i] = (char) (sum >> (56 - 8 * i));
	return s;
}

int
main(int argc, char** argv)
{
	const std::string folder = argc > 1 ? argv[1] : ".", path = folder + "/letters.bin", bad = folder + "/letters-bad.bin";
	const Ink o = Ring(-90, 270), u = Ring(180, 0), c = Ring(-45, -315);
	InkLetters* letters = NewInkLetters();
	EXPECT(Far(letters, o, "o") < 0);
	EXPECT(Set(letters, 'o', 0, o) && Set(letters, 'u', 0, u) && Set(letters, 'u', 1, u) && Set(letters, 'c', 1, c));
	EXPECT(HasInkLetter(letters, 'o', 0) && !HasInkLetter(letters, 'o', 1) && !HasInkLetter(letters, 'O', 0) && !HasInkLetter(letters, '!', 0) && !HasInkLetter(letters, 'o', 2));

	// the right letter is nearest, wherever and however large it was written
	for (double size : { 0.5, 10., 3000. })
	{
		const Ink ink = Ring(-90, 270, size, 100, -40);
		EXPECT(Far(letters, ink, "o") >= 0 && Far(letters, ink, "o") < 0.02);
		EXPECT(Far(letters, ink, "u") > 0.1 && Far(letters, ink, "c") > 0.1 && Far(letters, ink, "oo") > 0.1);
		EXPECT(Far(letters, Ring(180, 0, size), "u") < 0.02);
	}
	// what was never written, marks, nothing
	for (const char* s : { "x", "ox", "o.", "o'u", "", "\xe9" })
		EXPECT(Far(letters, o, s) < 0);
	EXPECT(Far(letters, o, std::string(71, 'o').c_str()) < 0 && Far(letters, o, std::string(5000, 'o').c_str()) < 0);
	// the numbers a plain step by step search gives
	const struct { const char* fText; double fFar; } plain[] = { { "u", 1.05527327 }, { "c", 1.31484930 }, { "oo", 0.49025964 }, { "cu", 1.16407080 }, { "uoc", 0.86655132 } };
	for (const auto& it : plain)
		EXPECT(fabs(Far(letters, o, it.fText) - it.fFar) < 1e-5);
	// no further than asked, and the same until then
	{
		InkShape* shape = NewInkShape(o.fPoints.data(), o.fCounts.data(), (long) o.fCounts.size());
		for (const char* s : { "o", "u", "c", "oo", "cu" })
		{
			const double far = InkLettersDistance(letters, shape, s);
			for (double most : { 0., 0.01, far * 0.5, far * 0.999, far * 1.001, 5. })
			{
				const double its = InkLettersDistance(letters, shape, s, most);
				EXPECT(most > far ? its == far : its >= far);
			}
		}
		FreeInkShape(shape);
	}
	EXPECT(InkLettersDistance(letters, nullptr, "o") < 0 && InkLettersDistance(nullptr, nullptr, "o") < 0);

	// what is no letter is refused and what was there stays; none forgets it
	const Ink dot { { { 5, 5 }, { 5, 5 } }, { 2 } }, none { {}, { 0 } };
	const Ink odd { { { 0, 0 }, { NAN, 3 } }, { 2 } }, vast { { { -3e38f, 0 }, { 3e38f, 1 } }, { 2 } };
	Ink dashes, much = Ring(0, 360 * 300);
	for (int i = 0; i < 13; i++)
	{
		dashes.fPoints.push_back({ (float) i, 0 });
		dashes.fPoints.push_back({ (float) i, 9 });
		dashes.fCounts.push_back(2);
	}
	while (much.fPoints.size() < 5000)
		much.fPoints.push_back({ (float) (much.fPoints.size() % 2 * 10), (float) (much.fPoints.size() % 3 * 5) });
	much.fCounts[0] = 5000;
	for (const Ink* ink : { &dot, &none, &odd, (const Ink*) &dashes, (const Ink*) &much })
		EXPECT(!Set(letters, 'o', 0, *ink));
	Set(letters, 'z', 0, vast);				// (either way, but no harm)
	EXPECT(SetInkLetter(letters, 'z', 0, nullptr, nullptr, 0) && !HasInkLetter(letters, 'z', 0));
	EXPECT(!Set(letters, '-', 0, o) && !Set(letters, 'o', 2, o) && !Set(letters, 'o', -1, o));
	EXPECT(Far(letters, o, "o") < 0.02);
	EXPECT(Set(letters, 'l', 0, { { { 0, 0 }, { 0, 9 } }, { 2 } }) && Set(letters, 'l', 1, { { { 0, 0 }, { 9, 0 } }, { 2 } }));

	// given back, a "c" as high as a "c" usually is, its foot a little under the line; and that again is the same letter
	Ink back { std::vector<InkReaderPoint>((size_t) kInkLetterPoints), std::vector<long>((size_t) kInkLetterStrokes) };
	EXPECT(GetInkLetter(letters, 'c', 0, back.fPoints.data(), back.fCounts.data()) == 0 && GetInkLetter(nullptr, 'c', 1, nullptr, nullptr) == 0);
	EXPECT(GetInkLetter(letters, 'c', 1, back.fPoints.data(), back.fCounts.data()) == 1 && back.fCounts[0] > 20 && back.fCounts[0] <= 41);
	back.fCounts.resize(1);
	back.fPoints.resize((size_t) back.fCounts[0]);
	float left = 9, top = 9, foot = -9;
	for (const InkReaderPoint& p : back.fPoints)
	{
		left = fminf(left, p.fX);
		top = fminf(top, p.fY);
		foot = fmaxf(foot, p.fY);
	}
	EXPECT(left == 0 && fabsf(top + 0.056f) < 0.001f && fabsf(foot - 1.087f) < 0.001f);
	EXPECT(Far(letters, back, "c") < 0.02);

	// kept
	EXPECT(SaveInkLetters(letters, path.c_str()));
#if defined(__unix__) || defined(__APPLE__)
	struct stat info;
	EXPECT(stat(path.c_str(), &info) == 0 && (info.st_mode & 0777) == 0600);
#endif
	InkLetters* again = LoadInkLetters(path.c_str());
	EXPECT(again != nullptr);
	for (const char* s : { "o", "u", "c", "ouc", "l" })
		EXPECT(Far(again, c, s) == Far(letters, c, s));
	EXPECT(!SaveInkLetters(letters, (folder + "/nowhere/letters").c_str()) && LoadInkLetters((folder + "/nowhere").c_str()) == nullptr);
	EXPECT(!SaveInkLetters(nullptr, path.c_str()) && LoadInkLetters(nullptr) == nullptr);

	// cut short, longer, changed: refused; with its sum put right, never more than refused
	const std::string whole = Bytes(path);
	EXPECT(Loads(bad, whole) && Loads(bad, Summed(whole)));
	EXPECT(!Loads(bad, whole + "x") && !Loads(bad, "") && !Loads(bad, std::string(64, '\xff')));
	for (size_t i = 0; i < whole.size(); i += 7)
	{
		std::string s = whole;
		s[i] = (char) (s[i] ^ 0x81);
		EXPECT(!Loads(bad, whole.substr(0, i)) && !Loads(bad, s));
		if (i + 8 < whole.size())
			Loads(bad, Summed(s));
	}
	for (size_t i : { 12, 13, 14, 15, 16 })		// the first letter's place, copy, strokes, and points in its stroke
	{
		std::string s = whole;
		s[i] = '\xff';
		EXPECT(!Loads(bad, Summed(s)));
	}
	remove(path.c_str());
	remove(bad.c_str());
	FreeInkLetters(again);
	FreeInkLetters(letters);
	if (failures == 0)
		printf("all passed\n");
	return failures != 0;
}
