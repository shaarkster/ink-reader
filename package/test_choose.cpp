// choose.inc on this computer: test_choose; no output but "ok" if all is well.
// test_choose - rom.bin: from the input's lines, Rosetta's guess<TAB>score..., "||", ours<TAB>chance..., the words chosen.
#define USER_WORDS
#include "../small/WordLists.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
typedef uint32_t Word; typedef uint8_t Byte; typedef uint16_t UniChar;
#include "letters.inc"
#include "choose.inc"
#include "cut.inc"
#include "inside.inc"

static int32_t	NotCompared(const char*, int32_t)	{ return -1; }

static const char*
Pick(const SmallWords* w, std::vector<char*> r, std::vector<UniChar> s, WholeWord* ours, long n)
{
	if (s[0] < kInkScore && n > 0 && IsWordForDegree(w, r.data(), s.data(), (long) r.size(), ours)) return ours[0].fText;
	Settle(ours, n);
	MIsTh(r[0], ours, n);
	bool letters = false;
	for (const char* p = r[0]; *p != 0; p++) letters = letters || IsLetter(*p) || (Byte) *p >= 128;
	static char room[kNumberRoom];
	const char* number = s[0] < kInkScore ? Number(w, r.data(), s.data(), (long) r.size(), room) : nullptr;
	if (number != nullptr) return number;
	if (!letters || s[0] >= kInkScore) return IsWordAfterAll(ours, n, s[0], kShortInkChance) || IsDecadeAfterAll(r[0], ours, n) || IsIAfterAll(r[0], ours, n) ? ours[0].fText : r[0];
	const char* degrees = Degrees(r.data(), s.data(), (long) r.size());
	if (Sure(w, r.data(), s.data(), (long) r.size())) return degrees != nullptr ? degrees : r[0];
	const char* chosen = KeepRosettas(r.data(), s.data(), (long) r.size(), ours);
	if (chosen == nullptr) chosen = Choose(w, r.data(), s.data(), (long) r.size(), ours, n, NotCompared);
	return Decade(chosen, room) ? room : chosen;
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
	struct { const char* fText; double fChance; UniChar fScore; bool fWord; } const after[] = {
		{ "water", .99, 900, true }, { "gets", -4, 900, true }, { "gets", -4.1, 900, false }, { "get", 4.5, 900, true }, { "to", 3.5, 900, true }, { "to", 3.4, 900, false }, { "a", 4.5, 900, false }, { "don't", 0, 900, true },
		{ "abcd1", 4, 900, false }, { "", 4.5, 900, false }, { "to", 4.5, 0, true }, { "to.", 4.25, 399, true }, { "be", 3.93, 899, false },
		{ "a", 4.5, 899, false }, { "18", 4.5, 899, false }, { "???", 4.5, 899, false },
		{ "too.", -4, 400, true }, { "too.", -4, 399, false }, { "too.", -4.1, 899, false }, { "to.", 3, 899, false } };	// (a number Rosetta hardly believes)
	for (const auto& a : after) { const WholeWord o = word(a.fText, a.fChance); CHECK(IsWordAfterAll(&o, 1, a.fScore, kShortInkChance) == a.fWord); }
	{ const WholeWord o = word("to", 4.5); CHECK(!IsWordAfterAll(&o, 1, 900)); }		// (newton-re's way)
	CHECK(!IsWordAfterAll(nullptr, 0, kInkScore));
	char x[] = "xqzz", y[] = "yqzz"; char* r[] = { x, y }; const UniChar s[] = { 200, 210 };
	WholeWord o = word("zzz", kUnsure / 1024. - .1);
	CHECK(Choose(&w, r, s, 2, &o, 1, NotCompared) == r[0]);		// ours is no help
	CHECK(Choose(&w, r, s, 2, nullptr, 0, NotCompared) == r[0]);
	o = word("yqzz", 4); CHECK(Choose(&w, r, s, 2, &o, 1, NotCompared) == r[1]);
	char degree[] = "\xa1" "F", of[] = "of"; char* f2[] = { degree, of }; const UniChar s2[] = { 134, 296 };
	CHECK(Sure(&w, f2, s2, 2)); degree[1] = 'f'; CHECK(!Sure(&w, f2, s2, 2));		// (ours has no degree sign)

	// a word of the user's own list only counts as a listed one, a little under (-10); others as before
	{ const std::vector<uint8_t> list = WordLists::UserList({ { "blorp", 0 }, { "o", 0 } }); SmallWords u = w; u.fLists[kUserList] = list.data();
	  CHECK(Language(&w, "blorp") == kNoWord && Language(&u, "blorp") == kListed - 1024 && Language(&u, "Blorp.") == kListed - 1024);
	  CHECK(Language(&u, "blorq") == kNoWord && Language(&u, "o") == Language(&w, "o"));
	  char a[] = "blorq", b[] = "blorp"; char* g[] = { a, b }; const UniChar c[] = { 200, 210 };
	  CHECK(Choose(&w, g, c, 2, nullptr, 0, NotCompared) == a && Choose(&u, g, c, 2, nullptr, 0, NotCompared) == b); }

	// a degree sign and its letter
	char k[] = "\xa1" "K", f[] = "\xa1" "F", c[] = "\xa1" "C.", all[] = "90" "\xa1" "K", other[] = "80" "\xa1" "F", right[] = "90" "\xa1" "C";
	{ char* g[] = { k, of, c, f }; UniChar a[] = { 120, 130, 140, 270 }; CHECK(Degrees(g, a, 4) == f && Sure(&w, g, a, 4)); a[3] = 271; CHECK(Degrees(g, a, 4) == nullptr); }
	{ char* g[] = { all, other, right }; const UniChar a[] = { 0, 10, 20 }; CHECK(Degrees(g, a, 3) == right); CHECK(Degrees(g + 1, a, 2) == nullptr); }
	{ char sign[] = "\xa1", none[] = ""; char* g[] = { sign, f }; const UniChar a[] = { 0, 0 }; CHECK(Degrees(g, a, 2) == nullptr); g[0] = none; CHECK(Degrees(g, a, 2) == nullptr); g[0] = of; CHECK(Degrees(g, a, 2) == nullptr); }
	// "go" read as a digit and a degree sign
	{ const WordLists go({ { "go", 0 } }, {}, {}); char d[] = "9\xa1", g1[] = "go", g2[] = "90", f2s[] = "90s"; std::vector<char*> g = { d, g2, g1 }; std::vector<UniChar> a = { 0, 50, 100 };
	  const auto pick = [&](const char* ours, double chance) { static WholeWord o1; o1 = word(ours, chance); return std::string(Pick(&go.fWords, g, a, &o1, 1)); };
	  CHECK(pick("go", 2) == "go" && pick("go", 1.9) == d && pick("gx", 5) == d); a[2]++; CHECK(pick("go", 5) == d); a[1] = 0; g[1] = f2s; CHECK(pick("gx", 5) == "90s");
	  for (const char* s : { "9\xa1" "F", "99\xa1", "\xa1", "9", "", "x\xa1" }) CHECK(!IsDigitAndDegree(s)); }
	// numbers read with letters like their digits, and "Me" for "the"
	{ char room[kNumberRoom], first[40]; const UniChar a[] = { 10, 70 };
	  const auto number = [&](const char* one, const char* two = "?") { snprintf(first, sizeof(first), "%s", one); char other[40]; snprintf(other, sizeof(other), "%s", two); char* g[] = { first, other }; const char* n = Number(&w, g, a, 2, room); return std::string(n == nullptr ? "" : n); };
	  CHECK(number("s-5\xa1" "F?") == "55\xa1" "F?" && number("5-5\xa1" "F") == "55\xa1" "F" && number("9O\xa1" "C.") == "90\xa1" "C." && number("90\xa1" "F") == "90\xa1" "F");
	  for (const char* s : { "5-9\xa1" "F", "50-55\xa1" "F", "\xa1" "F", "o\xa1" "F", "90\xa1" "K", "90\xa1", "90\xa1" "Fa", "1000\xa1" "F", "x5\xa1" "F", "-5\xa1" "F", "5-\xa1" "F", "90", "", "-", "\xa1" }) CHECK(number(s).empty());
	  CHECK(number("SOs") == "50s" && number("60s,") == "60s," && number("'8Os") == "'80s" && number("198O's.") == "1980's." && number("Gxs", "60s") == "60s");
	  for (const char* s : { "SOS", "Sos", "sOs", "SOsa", "OOs", "0s", "65s", "1450s", "2150s", "'s", "s", "100s", "19850s", "50", "50s,,,,,,,,,,,,,,,,,,,,", "111111111111111111111111s" }) CHECK(number(s).empty());
	  CHECK(number("ooo", "60s").empty()); const UniChar far[] = { 10, 71 }; char x1[] = "Gxs", x2[] = "60s"; char* g[] = { x1, x2 }; CHECK(Number(&w, g, far, 2, room) == nullptr); }
	{ const WordLists me({ { "me", 0 }, { "the", 0 } }, {}, {}); char m[] = "Me", t[] = "xx"; char* g[] = { m, t }; const UniChar a[] = { 0, 500 };
	  CHECK(Language(&me.fWords, "Me") != kNoWord && !Sure(&me.fWords, g, a, 2)); m[0] = 'm'; CHECK(Sure(&me.fWords, g, a, 2)); }
	{ WholeWord g[] = { word("to", 2.6), word("a", 2.5), word("the", 2.1) }; MIsTh("me", g, 3); CHECK(Equal(g[0].fText, "to")); MIsTh("Me", g, 3);
	  CHECK(Equal(g[0].fText, "the") && Equal(g[1].fText, "to") && Equal(g[2].fText, "a") && g[0].fScore == g[1].fScore); MIsTh("Me", g, 0); }
	{ const WordLists me({ { "me", 0 } }, {}, {}); char m[] = "Me", t[] = "xx"; char* g[] = { m, t }; const UniChar a[] = { 0, 500 }; WholeWord o1 = word("the", 4);
	  CHECK(Choose(&me.fWords, g, a, 2, &o1, 1, NotCompared) == o1.fText); WholeWord o2[] = { word("the", 2), word("me", 1.9) }; CHECK(Choose(&me.fWords, g, a, 2, o2, 2, NotCompared) == m); }
	{ WholeWord g[] = { word("me", 2.6), word("the", 1.5) }; MIsTh("Me", g, 2); CHECK(Equal(g[0].fText, "me")); }
	{ WholeWord g[] = { word("the", 2.6), word("The", 2.5) }; MIsTh("Me", g, 2); CHECK(Equal(g[0].fText, "the")); }
	{ const WordLists th({ { "this", 0 }, { "mis", 0 }, { "men", 0 }, { "mat", 0 }, { "then", 0 } }, {}, {}); const SmallWords* t = &th.fWords;
	  CHECK(MaybeTh(t, "Mis") && MaybeTh(t, "Mis.") && MaybeTh(t, "Men") && !MaybeTh(t, "Mat") && !MaybeTh(t, "mis") && !MaybeTh(t, "M") && !MaybeTh(t, "") && !MaybeTh(t, "Misisisisisisisis"));
	  CHECK(IsTh("this", "Mis") && IsTh("This.", "Mis") && !IsTh("tis", "Mis") && !IsTh("this", "Men") && !IsTh("this", "mis") && !IsTh("th", "M") && !IsTh("", "Mis"));
	  char m[] = "Mis", x[] = "xx"; char* g[] = { m, x }; const UniChar a[] = { 0, 500 }; CHECK(!Sure(t, g, a, 2)); WholeWord o1 = word("this", 4.4); CHECK(Choose(t, g, a, 2, &o1, 1, NotCompared) == o1.fText);
	  char n[] = "Men"; g[0] = n; o1 = word("Men", 3); CHECK(!Sure(t, g, a, 2) && Choose(t, g, a, 2, &o1, 1, NotCompared) == n); }
	{ char room[kNumberRoom], a1[] = "19705", a2[] = "1970s"; char* g[] = { a1, a2 }; UniChar a[] = { 0, 100 }; CHECK(Number(&w, g, a, 2, room) == a2); a[1]++; CHECK(Number(&w, g, a, 2, room) == nullptr); }
	for (const char* s : { "19705", "17005.", "20905" }) { std::string t = s; t[4] = 's'; CHECK(IsYears(s, t.c_str())); }
	CHECK(!IsYears("19715", "1971s") && !IsYears("16005", "1600s") && !IsYears("197055", "1970s") && !IsYears("19705", "1980s") && !IsYears("1970", "1970s") && !IsYears("", "") && !IsYears("2", "2"));
	CHECK(IsHundred("loo!", "100!") && IsHundred("IOO", "100") && IsHundred("looo", "1000") && !IsHundred("look", "100") && !IsHundred("lo", "10") && !IsHundred("loo", "10") && !IsHundred("loo", "1000") && !IsHundred("too", "100") && !IsHundred("", ""));
	for (const char* s : { "60s", "'50s", "1980s", "2010s.", "1700s?!" }) CHECK(IsDecade(s) && Language(&w, s) == kListed);
	for (const char* s : { "", "'", "s", "0s", "00s", "65s", "100s", "1650s", "2100s", "19700s", "60", "60sa", "60's", "SOs", "60s,a" }) CHECK(!IsDecade(s));
	{ WholeWord o1 = word("1970s", -9); CHECK(IsDecadeAfterAll("19705", &o1, 1) && IsDecadeAfterAll("1970", &o1, 1) && IsDecadeAfterAll("l97O5.", &o1, 1) && !IsDecadeAfterAll("18705", &o1, 1) && !IsDecadeAfterAll("19", &o1, 1)
	  && !IsDecadeAfterAll("", &o1, 1) && !IsDecadeAfterAll("19705", &o1, 0)); o1 = word("19705", 0); CHECK(!IsDecadeAfterAll("19705", &o1, 1)); }
	{ WholeWord o1 = word("I", 4.31); CHECK(IsIAfterAll("1", &o1, 1) && IsIAfterAll("5", &o1, 1) && !IsIAfterAll("1.", &o1, 1) && !IsIAfterAll("11", &o1, 1) && !IsIAfterAll("l", &o1, 1) && !IsIAfterAll("", &o1, 1) && !IsIAfterAll("1", &o1, 0)); o1.fScore = 4 * 65536; CHECK(!IsIAfterAll("1", &o1, 1)); }
	{ char room[kNumberRoom], a1[] = "405", a2[] = "40s"; char* g[] = { a1, a2 }; const UniChar a[] = { 0, 46 }; CHECK(Number(&w, g, a, 2, room) == nullptr); a1[2] = 'S'; CHECK(Equal(Number(&w, g, a, 2, room), "40s")); }
	// a word of ours that Rosetta has far down
	{ const WordLists won({ { "wonder", 0 } }, {}, {}); char a1[] = "wondw", a2[] = "wonder"; char* g[] = { a1, a2 }; const UniChar a[] = { 120, 900 }; WholeWord o1 = word("wonder", -3.5); CHECK(Choose(&won.fWords, g, a, 2, &o1, 1, NotCompared) == o1.fText); }
	// a frequent word stays, if ours is unsure
	{ const WordLists now({ { "now", 0 }, { "wide", 0 } }, {}, { { "now", 3 }, { "wide", 3 } }); char n[] = "now"; char* g[] = { n }; const UniChar a[] = { 400 }; WholeWord o1 = word("wide", -.1);
	  CHECK(Choose(&now.fWords, g, a, 1, &o1, 1, NotCompared) == n); o1.fScore = 0; CHECK(Choose(&now.fWords, g, a, 1, &o1, 1, NotCompared) == o1.fText); }
	// odd endings
	for (const char* s : { "", ".", "a", "a.", "a...", "a?!", "a??", "a!?!", "a.\"", "a,\"", "a?'", "a\".", "a\";", "a'\"", "don't", "a.)", "a).", ".com", "it's?", "\"" }) CHECK(!OddEnding(s));
	for (const char* s : { "a;\"", "a,?", "a?.", "a,.", "a.;", "a:.", "a;;", "a:'", "a,.\"", "a\",?" }) CHECK(OddEnding(s));
	{ WholeWord g[] = { word("a;\"", 1), word("b", 0), word("c", 0), word("d,?", -3), word("e", -4) }; Settle(g, 5);
	  const char* want[] = { "b", "c", "a;\"", "e", "d,?" }; for (int i = 0; i < 5; i++) CHECK(Equal(g[i].fText, want[i])); CHECK(g[2].fScore == -65536 && g[1].fScore == 0); Settle(g, 0); }
	// a long word may be less sure
	{ char t[] = "xyoooo"; char* g[] = { t }; const UniChar a[] = { 300 }; WholeWord o1 = word("ooo", -17.9); CHECK(Choose(&w, g, a, 1, &o1, 1, NotCompared) == o1.fText);
	  o1.fScore = -19 * 65536; CHECK(Choose(&w, g, a, 1, &o1, 1, NotCompared) == t); }
	{ const WordLists ten({ { "oooooooooo", 0 } }, {}, {}); char t[] = "xyoooo"; char* g[] = { t }; const UniChar a[] = { 300 }; WholeWord o1 = word("oooooooooo", -22.4);
	  CHECK(Choose(&ten.fWords, g, a, 1, &o1, 1, NotCompared) == o1.fText); o1.fScore = -22 * 65536 - 32768 - 65; CHECK(Choose(&ten.fWords, g, a, 1, &o1, 1, NotCompared) == t); }

	{ const WholeWord bad = word("these,", -4.6), fair = word("asset.", -4.4);
	  CHECK(CutWorthTrying(&w, "Megas", &bad) && !CutWorthTrying(&w, "Megas", &fair) && !CutWorthTrying(&w, "oo", &bad)); }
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
	// the writer's letters: "o" is round, "l" a line, "i" a line with a dot; sizes and places as written do not matter
	{ std::string bytes; uint8_t one[kLetterRoom]; std::vector<WholePoint> ring, line, dotted;
	  for (int i = 0; i <= 32; i++) ring.push_back({ (int32_t) lround(4000 + 300 * sin(i * M_PI / 16)), (int32_t) lround(900 - 300 * cos(i * M_PI / 16)) });
	  for (int i = 0; i <= 20; i++) line.push_back({ 70, 50 * i });
	  dotted = line; dotted.push_back({ 70, -400 }); dotted.push_back({ 74, -396 });
	  const long whole[] = { 33, 21 }, two[] = { 21, 2 };
	  const auto add = [&](char c, int copy, const std::vector<WholePoint>& p, const long* counts, long strokes) { const long n = MakeLetter(LetterPlace(c), copy, p.data(), counts, strokes, one); bytes.append((char*) one, (size_t) n); return n; };
	  CHECK(add('o', 0, ring, whole, 1) > 0 && add('l', 1, line, whole + 1, 1) > 0 && add('i', 0, dotted, two, 2) > 0 && LetterPlace('z') == 61 && LetterPlace('.') < 0);
	  CHECK(MakeLetter(0, 0, line.data(), two + 1, 0, one) == 0); const WholePoint dot = { 5, 5 }; const long single = 1; CHECK(MakeLetter(0, 0, &dot, &single, 1, one) == 0);
	  { std::vector<WholePoint> flat; for (int i = 0; i < 9; i++) flat.push_back({ i * 1000, i % 2 * 100 }); const long nine = 9; CHECK(MakeLetter(35, 0, flat.data(), &nine, 1, one) > 0); }	// (as wide as may be)
	  const Letters l = { (const uint8_t*) bytes.data(), (long) bytes.size() }; CHECK(FindLetter(&l, LetterPlace('l'), 0) != nullptr && FindLetter(&l, LetterPlace('a'), 0) == nullptr);
	  // as written in a box, a stroke at a time: the same letter in the end; what is over the edge is kept at it, a full letter takes no more
	  { uint8_t box[kLetterRoom] = { (uint8_t) (LetterPlace('i') * 2), 0 }, made[2 * kLetterRoom]; WholePoint room[kLetterPoints];
	    CHECK(AddStroke(box, 21, [](long i) { return WholePoint{ 120, 80 + 5 * (int32_t) i }; }) == 3 + 2 * 21);
	    const long size = AddStroke(box, 2, [](long i) { return WholePoint{ 120 + (int32_t) i, 40 }; }); CHECK(size == 4 + 2 * 23 && box[1] == 2 && box[2] == 21 && box[3] == 2 && LetterSize(box, size) == size);
	    const long n = MakeLetters(box, size, made, room), m = MakeLetter(LetterPlace('i'), 0, dotted.data(), two, 2, one); CHECK(n > 0 && n <= size && m > 0);
	    CHECK(made[0] == one[0] && made[1] == 2 && LetterSize(made, n) == n && abs(made[5] - one[5]) <= 1);
	    std::string all((char*) box, (size_t) size); all += all; uint8_t both[2 * kLetterRoom]; CHECK(MakeLetters((const uint8_t*) all.data(), (long) all.size(), both, room) == 2 * n && memcmp(both + n, made, (size_t) n) == 0);
	    for (long cut = 0; cut < 2 * size; cut++) CHECK(MakeLetters((const uint8_t*) all.data(), cut, both, room) == (cut < size ? 0 : n));
	    for (size_t i = 0; i < all.size(); i++) for (int v = 0; v < 256; v++)		// damaged: never longer than it was, and whole
	    { std::string bad = all; bad[i] = (char) v; const long got = MakeLetters((const uint8_t*) bad.data(), (long) bad.size(), both, room); CHECK(got >= 0 && got <= (long) bad.size()); long at = 0; while (at < got) { const long z = LetterSize(both + at, got - at); CHECK(z > 0); if (z == 0) break; at += z; } }
	    uint8_t edge[kLetterRoom] = { 0, 0 }; CHECK(AddStroke(edge, 2, [](long i) { return WholePoint{ i ? 9999 : -9999, i ? -9999 : 9999 }; }) == 7 && edge[3] == 0 && edge[4] == 255 && edge[5] == 255 && edge[6] == 0);
	    CHECK(AddStroke(edge, 0, [](long) { return WholePoint{ 0, 0 }; }) == 0);
	    uint8_t many[kLetterRoom] = { 0, 0 }; const auto dash = [](long i) { return WholePoint{ (int32_t) i * 9, 50 }; };
	    for (int s = 0; s < kLetterStrokes; s++) CHECK(AddStroke(many, 3, dash) == 2 + 7 * (s + 1));
	    CHECK(AddStroke(many, 3, dash) == 0);
	    const auto far = [](long i) { return WholePoint{ i % 2 ? 200 : 0, 50 }; }; uint8_t full[kLetterRoom] = { 0, 0 }; CHECK(AddStroke(full, kLetterPoints, far) == 3 + 2 * kLetterPoints);
	    CHECK(AddStroke(full, 1, far) == 0); uint8_t over[kLetterRoom] = { 0, 0 }; CHECK(AddStroke(over, kLetterPoints + 1, far) == 0); }
	  std::vector<WholePoint> ink = ring; for (const WholePoint& p : line) ink.push_back({ p.fX * 3 + 5000, p.fY }); 		// "ol"
	  const long n = WholeMoves(std::vector<WholePoint>(ink).data(), whole, 2, nullptr, 400); CHECK(n > 0); std::vector<int32_t> moves((size_t) n * 3), room(ComparingRoom(n, 400) / 4 + 1); WholeMoves(ink.data(), whole, 2, moves.data(), n);
	  Comparing c; BeginComparing(&c, &l, moves.data(), n, 400, room.data());
	  const int32_t right = FarFrom(&c, "ol", kTooFar), wrong = FarFrom(&c, "lo", kTooFar); CHECK(right >= 0 && right < 250 && wrong > 2 * right && wrong < kTooFar);
	  CHECK(FarFrom(&c, "ol", right) == right && FarFrom(&c, "lo", right) > right && FarFrom(&c, "ol", 0) > 0);
	  CHECK(FarFrom(&c, "o.", kTooFar) < 0 && FarFrom(&c, "a", kTooFar) < 0 && FarFrom(&c, "", kTooFar) < 0 && FarFrom(&c, "oooooooooooooooooooooooooooooo", kTooFar) < 0);
	  // chosen by them: a listed word little worse and nearer; never one that is not listed, has a digit, or is as far
	  const WordLists son({ { "son", 0 }, { "sun", 0 } }, {}, {}); const SmallWords* s = &son.fWords; char a1[] = "Son.", a2[] = "sun", a3[] = "sxn", a4[] = "s0n"; const UniChar at[] = { 40, 50, 41, 41 };
	  const auto near = [](const char* t) { return [t](const char* text, int32_t most) { return strcmp(text, t) == 0 ? 100 : most < 400 ? kTooFar : 400; }; };
	  char* g[] = { a1, a2 }; char* h[] = { a1, a3 }; char* k[] = { a1, a4 };
	  CHECK(Choose(s, g, at, 2, nullptr, 0, near("Sun")) == a2 && Choose(s, g, at, 2, nullptr, 0, near("Son")) == a1 && Choose(s, g, at, 2, nullptr, 0, near("x")) == a1 && Choose(s, g, at, 2, nullptr, 0, NotCompared) == a1);
	  CHECK(Choose(s, h, at + 1, 2, nullptr, 0, near("Sxn")) == a1 && Choose(s, k, at + 1, 2, nullptr, 0, near("S0n")) == a1); }
	// an acronym Rosetta is sure of stays, if we read nothing well
	{ char a[] = "AW0L", b[] = "AWOL", c[] = "Awol"; char* g[] = { a, b, c }; UniChar at[] = { 0, 45, 120 }; WholeWord o[1]; strcpy(o[0].fText, "took"); o[0].fScore = -11 * 65536;
	  CHECK(KeepRosettas(g, at, 3, o) == b); at[1] = 46; CHECK(KeepRosettas(g, at, 3, o) == nullptr); at[1] = 45; o[0].fScore = -10 * 65536; CHECK(KeepRosettas(g, at, 3, o) == nullptr);
	  o[0].fScore = -11 * 65536; at[0] = at[1] = 46; CHECK(KeepRosettas(g, at, 3, o) == nullptr); at[0] = at[1] = 0; CHECK(KeepRosettas(g, at, 1, o) == nullptr); CHECK(KeepRosettas(g + 1, at, 1, o) == b); }
	// capitals inside a sentence
	CHECK(EndsSentence("") && EndsSentence("go.") && EndsSentence("go?\")") && EndsSentence("it!'") && !EndsSentence("go,") && !EndsSentence("go") && !EndsSentence("\"a\""));
	{ const WordLists some({ { "climb", 0 }, { "sun", 0 }, { "Paris", 0 }, { "what", 0 }, { "Mark", 0 }, { "a", 0 } }, { { "mark", 0 }, { "crow", 0 } }, { { "sung", 2 } }); const SmallWords* l = &some.fWords;
	  for (const char* s : { "climb", "sun", "mark", "crow.", "sung", "what?" }) CHECK(ListedSmall(l, s));
	  for (const char* s : { "paris", "clim", "climbs", "", ".", "su", "zoo" }) CHECK(!ListedSmall(l, s));
	  // a first stroke 10 high, the others 10 (then the first letter is small) or 6 (a capital) above its foot
	  const auto heights = [](int32_t first, int32_t rest) { const WholePoint p[] = { { 0, -first }, { 0, 0 }, { 5, -rest }, { 5, 3 } }; const long c[] = { 2, 2 }; return MeasureHeights(p, c, 2); };
	  const WholePoint alone[] = { { 0, 0 }, { 5, 9 } }; const long two = 2; CHECK(MeasureHeights(alone, &two, 1).fRest == 0 && heights(10, 6).fFirst == 10 && heights(10, 6).fRest == 6 && heights(10, -1).fRest == 0);
	  CHECK(FirstHeight("Sun", heights(10, 10)) == 38 && FirstHeight("What", heights(10, 10)) == 64 && FirstHeight("Climb", heights(6, 10)) == 38 && FirstHeight("Then", heights(9, 9)) == 0 && FirstHeight("Sun", { 5, 0 }) == 0);
	  char at[80]; WholeWord o[2]; o[0].fScore = o[1].fScore = 0; const auto ink = [&](const char* a, const char* b) { strcpy(o[0].fText, a); strcpy(o[1].fText, b); };
	  const auto now = [&](const char* s, Heights h) { return std::string(SmallInside(l, s, [&](long i) { return o[i].fText; }, 2, h, at, o)); };
	  const auto plain = [&](const char* s, Heights h) { return std::string(SmallInside(l, s, [&](long i) { return o[i].fText; }, 2, h, at)); };		// (newton-re's way)
	  ink("Sun", "sun"); CHECK(plain("Sun", { 0, 0 }) == "Sun" && plain("SUN", { 0, 0 }) == "SUN"); ink("sun", "Sun"); CHECK(plain("Sun", { 0, 0 }) == "sun" && plain("SUN", heights(5, 10)) == "SUN");
	  ink("sun", "Sun"); CHECK(now("Sun", { 0, 0 }) == "sun" && now("Sun", heights(10, 8)) == "sun" && now("Sun", heights(10, 6)) == "Sun" && now("sun", heights(10, 10)) == "sun");
	  ink("Sun", "sun"); CHECK(now("Sun", { 0, 0 }) == "sun"); o[1].fScore = -4 * 65536; CHECK(now("Sun", { 0, 0 }) == "sun"); o[1].fScore = -32767 * 65536; CHECK(now("Sun", { 0, 0 }) == "Sun"); o[1].fScore = -4 * 65536 - 1;
	  CHECK(now("Sun", { 0, 0 }) == "Sun" && now("Sun", heights(10, 8)) == "Sun" && now("Sun", heights(10, 10)) == "sun");
	  ink("crow", "Crow."); CHECK(now("Crow.", { 0, 0 }) == "crow.");
	  ink("paris", "SUN"); CHECK(now("Paris", heights(5, 10)) == "Paris" && now("SUN", heights(5, 10)) == "SUN" && now("Mark", { 0, 0 }) == "Mark" && Listed(l, "paris"));
	  o[1].fScore = 0; ink("ot", "sun"); CHECK(now("SUN", { 0, 0 }) == "sun" && now("SUN", heights(10, 6)) == "SUN"); ink("Sun", "crow"); CHECK(now("SUN", heights(5, 10)) == "SUN");
	  ink("a", "A"); CHECK(now("A", { 0, 0 }) == "A");
	  CHECK(now((std::string("S") + std::string(75, 'u')).c_str(), heights(5, 10)).size() == 76); }
	puts("ok");
}
