// choose.inc on this computer: test_choose; no output but "ok" if all is well.
// test_choose - rom.bin: from the input's lines, Rosetta's guess<TAB>score..., "||", ours<TAB>chance..., the words chosen.
#include "../small/WordLists.h"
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
Pick(const SmallWords* w, std::vector<char*> r, std::vector<UniChar> s, WholeWord* ours, long n)
{
	Settle(ours, n);
	bool letters = false;
	for (const char* p = r[0]; *p != 0; p++) letters = letters || IsLetter(*p) || (Byte) *p >= 128;
	if (!letters || s[0] >= kInkScore) return IsWordAfterAll(ours, n, s[0] >= kInkScore) ? ours[0].fText : r[0];
	const char* degrees = Degrees(r.data(), s.data(), (long) r.size());
	return Sure(w, r.data(), s.data(), (long) r.size()) ? degrees != nullptr ? degrees : r[0] : Choose(w, r.data(), s.data(), (long) r.size(), ours, n);
}

#define CHECK(x) do if (!(x)) { printf("line %d: %s\n", __LINE__, #x); return 1; } while (0)
int
main(int argc, char** argv)
{
	const bool lines = argc > 1 && strcmp(argv[1], "-") == 0;
	const WordLists made({ { "o", 0 }, { "Oo", 0 } }, { { "ooo", 0 } }, { { "o", 3 } });
	SmallWords w = made.fWords;
	std::string rom;
	if (lines)
	{
		FILE* f = argc > 2 ? fopen(argv[2], "rb") : nullptr;
		if (f != nullptr)
		{
			for (int c; (c = fgetc(f)) != EOF;) rom += (char) c;
			fclose(f);
		}
		if (rom.size() < kRomNeeded || !OpenSmallWords(&w, (const uint8_t*) rom.data())) { printf("not the US 2.1 ROM (717006)\n"); return 1; }
	}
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

	CHECK(Language(&w, "o") == kListed + 4608 && Language(&w, "\"OO!") == kListed && Language(&w, "ooo") == kListed);
	CHECK(Language(&w, "oooo") == kNoWord && Language(&w, "x") == kNoWord && Language(&w, "ox") == kNoWord && Language(&w, "") == kNoWord && Language(&w, ".") == kNoWord);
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

	// a degree sign and its letter
	char k[] = "\xa1" "K", f[] = "\xa1" "F", c[] = "\xa1" "C.", all[] = "90" "\xa1" "K", other[] = "80" "\xa1" "F", right[] = "90" "\xa1" "C";
	{ char* g[] = { k, of, c, f }; UniChar a[] = { 120, 130, 140, 270 }; CHECK(Degrees(g, a, 4) == f && Sure(&w, g, a, 4)); a[3] = 271; CHECK(Degrees(g, a, 4) == nullptr); }
	{ char* g[] = { all, other, right }; const UniChar a[] = { 0, 10, 20 }; CHECK(Degrees(g, a, 3) == right); CHECK(Degrees(g + 1, a, 2) == nullptr); }
	{ char sign[] = "\xa1", none[] = ""; char* g[] = { sign, f }; const UniChar a[] = { 0, 0 }; CHECK(Degrees(g, a, 2) == nullptr); g[0] = none; CHECK(Degrees(g, a, 2) == nullptr); g[0] = of; CHECK(Degrees(g, a, 2) == nullptr); }
	// odd endings
	for (const char* s : { "", ".", "a", "a.", "a...", "a?!", "a??", "a!?!", "a.\"", "a,\"", "a?'", "a\".", "a\";", "a'\"", "don't", "a.)", "a).", ".com", "it's?", "\"" }) CHECK(!OddEnding(s));
	for (const char* s : { "a;\"", "a,?", "a?.", "a,.", "a.;", "a:.", "a;;", "a:'", "a,.\"", "a\",?" }) CHECK(OddEnding(s));
	{ WholeWord g[] = { word("a;\"", 1), word("b", 0), word("c", 0), word("d,?", -3), word("e", -4) }; Settle(g, 5);
	  const char* want[] = { "b", "c", "a;\"", "e", "d,?" }; for (int i = 0; i < 5; i++) CHECK(Equal(g[i].fText, want[i])); CHECK(g[2].fScore == -65536 && g[1].fScore == 0); Settle(g, 0); }
	// a long word may be less sure
	{ char t[] = "xyoooo"; char* g[] = { t }; const UniChar a[] = { 300 }; WholeWord o1 = word("ooo", -11.9); CHECK(Choose(&w, g, a, 1, &o1, 1) == o1.fText);
	  o1.fScore = -13 * 65536; CHECK(Choose(&w, g, a, 1, &o1, 1) == t); }
	{ const WordLists ten({ { "oooooooooo", 0 } }, {}, {}); char t[] = "xyoooo"; char* g[] = { t }; const UniChar a[] = { 300 }; WholeWord o1 = word("oooooooooo", -14.9);
	  CHECK(Choose(&ten.fWords, g, a, 1, &o1, 1) == o1.fText); o1.fScore = -15 * 65536 - 65; CHECK(Choose(&ten.fWords, g, a, 1, &o1, 1) == t); }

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
