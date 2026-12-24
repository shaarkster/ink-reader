// choose.inc on this computer: test_choose FOLDER (with small-words.bin, which test_SmallReader made there); no output but "ok" if all is well.
// With "-" for the folder and a word list: from the input's lines, Rosetta's guess<TAB>score..., "||", ours<TAB>chance..., the words chosen.
#include "../small/SmallReader.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
typedef uint32_t Word; typedef uint8_t Byte; typedef uint16_t UniChar;
#include "choose.inc"
#include "cut.inc"

static const char*
Pick(const SmallWords* w, std::vector<char*> r, std::vector<UniChar> s, const WholeWord* ours, long n)
{
	bool letters = false;
	for (const char* p = r[0]; *p != 0; p++) letters = letters || IsLetter(*p) || (Byte) *p >= 128;
	if (!letters || s[0] >= kInkScore) return IsWordAfterAll(ours, n, s[0] >= kInkScore) ? ours[0].fText : r[0];
	return Sure(w, r.data(), s.data(), (long) r.size()) ? r[0] : Choose(w, r.data(), s.data(), (long) r.size(), ours, n);
}

#define CHECK(x) do if (!(x)) { printf("line %d: %s\n", __LINE__, #x); return 1; } while (0)
int
main(int argc, char** argv)
{
	if (argc < 2) return 2;
	const bool lines = strcmp(argv[1], "-") == 0;
	std::string b; FILE* f = fopen(lines && argc > 2 ? argv[2] : (std::string(argv[1]) + "/small-words.bin").c_str(), "rb");
	if (f == nullptr) { printf("no word list\n"); return 1; }
	for (int c; (c = fgetc(f)) != EOF;) b += (char) c;
	fclose(f);
	SmallWords w;
	CHECK(OpenSmallWords(&w, (const uint8_t*) b.data(), b.size()));
	static char l[9999];
	while (lines && fgets(l, sizeof(l), stdin) != nullptr)
	{
		l[strcspn(l, "\n")] = 0;
		std::vector<char*> r; std::vector<UniChar> s; WholeWord o[kOurs]; long n = 0; bool second = false;
		for (char* p = strtok(l, "\t"); p != nullptr; p = strtok(nullptr, "\t"))
		{
			if (strcmp(p, "||") == 0) { second = true; continue; }
			char* v = strtok(nullptr, "\t");
			if (v == nullptr) break;
			if (!second) r.push_back(p), s.push_back((UniChar) atoi(v));
			else if (n < kOurs) snprintf(o[n].fText, sizeof(o[n].fText), "%s", p), o[n++].fScore = (int32_t) lround(atof(v) * 65536);
		}
		puts(r.empty() ? "" : Pick(&w, r, s, o, n));
	}
	if (lines) return 0;

	auto word = [](const char* text, double chance) { WholeWord o; memset(&o, 0, sizeof(o)); snprintf(o.fText, sizeof(o.fText), "%s", text); o.fScore = (int32_t) (chance * 65536); return o; };
	struct { const char* fText; double fChance; bool fInk, fWord; } const after[] = {
		{ "water", .99, true, true }, { "gets", -4, true, true }, { "gets", -4.1, true, false }, { "get", 4.5, true, false }, { "don't", 0, true, true },
		{ "abcd1", 4, true, false }, { "", 4.5, true, false }, { "to", 4.5, false, true }, { "to.", 4.25, false, true }, { "be", 3.93, false, false },
		{ "a", 4.5, false, false }, { "18", 4.5, false, false }, { "???", 4.5, false, false } };
	for (const auto& a : after) { const WholeWord o = word(a.fText, a.fChance); CHECK(IsWordAfterAll(&o, 1, a.fInk) == a.fWord); }
	CHECK(!IsWordAfterAll(nullptr, 0, true));
	char x[] = "xqzz", y[] = "yqzz"; char* r[] = { x, y }; const UniChar s[] = { 200, 210 };
	WholeWord o = word("zzz", kUnsure / 1024. - .1);
	CHECK(Choose(&w, r, s, 2, &o, 1) == r[0]);		// ours is no help
	CHECK(Choose(&w, r, s, 2, nullptr, 0) == r[0]);
	o = word("yqzz", 4); CHECK(Choose(&w, r, s, 2, &o, 1) == r[1]);
	char degree[] = "\xa1" "F", of[] = "of"; char* f2[] = { degree, of }; const UniChar s2[] = { 134, 296 };
	CHECK(Sure(&w, f2, s2, 2)); degree[1] = 'f'; CHECK(!Sure(&w, f2, s2, 2));		// (ours has no degree sign)

	// cutting: a piece is read as what stands under its first stroke's left, "?" for more than was meant
	struct Case { std::vector<int> fLefts; const char* fWant; double fChance; const char* fSay; int fMost; };
	const Case cases[] = {
		{ { 0, 20, 100, 120 }, "at on", 3, "at", 2 }, { { 100, 120, 0, 20 }, "at on", 3, "at", 2 },		// (in any order written)
		{ { 0, 20, 100, 120 }, "", .9, "at", 2 }, { { 0, 20, 100, 120 }, "", 3, "a", 2 }, { { 0, 20, 100, 120 }, "", 3, "a1", 2 },
		{ { 0, 20, 40, 60 }, "", 3, "at", 2 }, { { 0 }, "", 3, "at", 2 }, { { 0, 100, 200, 300, 400, 500 }, "at on", 3, "at", 6 }, { { 0, 100, 200, 300 }, "at on on on", 3, "at", 1 } };		// (as few pieces as will do)
	for (const Case& c : cases)
	{
		std::vector<WholePoint> p; std::vector<long> n;
		for (int x : c.fLefts) for (int j = 0; j < 3; j++) { if (j == 0) n.push_back(3); p.push_back({ (x + 9 * j) * 8, j * 160 }); }
		std::vector<WholePoint> room(p.size()); WholeWord cut; cut.fText[0] = 0;
		const bool done = Cut(p.data(), n.data(), (long) n.size(), room.data(), &cut, [&](const WholePoint* q, const long*, long some, WholeWord* to) {
			int32_t least = q[0].fX; for (long i = 0; i < 3 * some; i++) least = std::min(least, q[i].fX);
			*to = word(least == 0 ? c.fSay : "on", c.fChance); return some <= c.fMost; });
		CHECK(done == (c.fWant[0] != 0));
		CHECK(strcmp(cut.fText, c.fWant) == 0);
	}
	puts("ok");
}
