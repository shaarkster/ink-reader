// Which guess to believe (InkChooser.h): made-up guesses whose answer is plain, and odd ones that must do no harm.
#include "InkChooser.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

static int failures = 0;
#define EXPECT(cond) do { if (!(cond)) { failures++; fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

static long gAsked = 0;

// A few words are common, the rest are none
static double
Chance(void* context, const char* text, bool* listed)
{
	EXPECT(context == &gAsked);
	gAsked++;
	for (const char* word : { "water", "Water", "the", "it's", "come" })
		if (strcmp(text, word) == 0)
		{
			*listed = true;
			return -7;
		}
	return -20;
}

static std::string
Choose(const std::vector<InkGuess>& rosettas, const std::vector<InkGuess>& ours, const char* other = nullptr)
{
	const char* s = ChooseInkGuess(rosettas.data(), (long) rosettas.size(), ours.data(), (long) ours.size(), other, Chance, &gAsked);
	return s != nullptr ? s : "(nil)";
}

int
main()
{
	// each reader's word when it is a word and the other's is none, whoever has it
	EXPECT(Choose({ { "wateni", 200 }, { "waten", 260 } }, { { "water", 3 }, { "wafer", -4 } }) == "water");
	EXPECT(Choose({ { "water", 20 }, { "waten", 260 } }, { { "wqter", -6 }, { "wgter", -6.5 } }) == "water");
	// as Rosetta spells it when both have it: capitals and marks are not another word
	EXPECT(Choose({ { "Water", 50 } }, { { "water", 2 } }) == "Water");
	EXPECT(Choose({ { "it's", 50 } }, { { "its", 2 } }) == "it's");
	// dates and times are Rosetta's, marks around them or not
	for (const char* s : { "12/24/2026", "7:30", "(7:30)", "1/2." })
		EXPECT(Choose({ { s, 300 } }, { { "the", 5 } }) == s);
	for (const char* s : { "7:", "123/4", "1/2/3/4", "1/23456", "/2" })
		EXPECT(Choose({ { s, 600 }, { "x", 620 } }, { { "the", 5 }, { "tho", -7 } }) == "the");
	// a long word too is not left for one far under it in both lists, though that is likelier
	EXPECT(Choose({ { "waterfall", 120 }, { "the", 520 } }, { { "Waterfall", -4.5 }, { "the", -14.2 } }) == "waterfall");
	// a mark alone stands, and a number Rosetta is sure of when the reader is not
	EXPECT(Choose({ { ".", 120 } }, { { "the", 5 } }) == ".");
	EXPECT(Choose({ { "50", 0 } }, { { "the", 1.4 } }) == "50");
	EXPECT(Choose({ { "10%", 105 } }, { { "the", -3.4 } }) == "10%");
	EXPECT(Choose({ { "10%", 105 } }, { { "the", 3.4 } }) == "the");
	EXPECT(Choose({ { "50", 0 } }, { { "the", 4 } }) == "the");
	// so does a long word both have first, as Rosetta spells it; a short one is weighed
	EXPECT(Choose({ { "Wqters", 187 } }, { { "wqters", -9.7 }, { "water", -10.3 } }) == "Wqters");
	EXPECT(Choose({ { "tne", 300 } }, { { "tne", -9.7 }, { "the", -9.8 } }) == "the");
	// what neither has can win too, and is asked for only if given
	EXPECT(Choose({ { "wqtr", 500 } }, {}, "water") == "water");
	// nothing, one side alone, empty or too long guesses
	EXPECT(Choose({}, {}) == "(nil)");
	EXPECT(Choose({}, {}, "the") == "the");
	EXPECT(Choose({}, { { "come", 1 } }) == "come");
	EXPECT(Choose({ { "", 0 }, { "come", 90 } }, { { "", 0 } }) == "come");
	EXPECT(Choose({ { std::string(72, 'a').c_str(), 0 } }, {}) == "(nil)");
	const std::string longest(71, 'a');
	EXPECT(Choose({ { longest.c_str(), 0 } }, {}) == longest);
	EXPECT(Choose({ { ",", 100 } }, {}) == ",");
	// no more than 16 of each are looked at
	std::vector<InkGuess> many(40, { "zz", 100 });
	std::vector<std::string> names;
	for (int i = 0; i < 40; i++)
		names.push_back("q" + std::string((size_t) i + 1, 'z'));
	for (size_t i = 0; i < 40; i++)
		many[i] = { names[i].c_str(), 100.0 + (double) i };
	many[39].fText = "the";
	EXPECT(Choose(many, many, "come") != "the");
	// letters alone are asked about: no numbers, no marks
	gAsked = 0;
	Choose({ { "1980", 100 }, { "?", 200 }, { "4th", 300 } }, { { "60\xa1", 1 } });
	EXPECT(gAsked == 0);

	// drawn in the writer's letters: a close guess more like the ink is taken, a far one or one that cannot be drawn is not
	const std::vector<InkGuess> close[2] = { { { "Come.", 100 }, { "Cane", 130 } }, { { "come", 1 }, { "cane", 0.5 }, { "c'e", 0.2 } } };
	auto drawn = [&](InkWordDistance distance) { return std::string(ChooseInkGuess(close[0].data(), 2, close[1].data(), 3, nullptr, Chance, &gAsked, distance)); };
	const std::string before = drawn(nullptr);
	EXPECT(before == "Come.");
	EXPECT(drawn([](void*, const char* s, double) { EXPECT(strcmp(s, "C'e") == 0 || s[0] == 'C'); return strcmp(s, "Cane") == 0 ? 0.1 : s[1] == '\'' ? -1 : 0.6; }) == "Cane");
	EXPECT(drawn([](void*, const char* s, double) { return strcmp(s, "Cane") == 0 ? 0.199 : 0.2; }) == before);
	EXPECT(drawn([](void*, const char*, double) { return -1.; }) == before);
	EXPECT(drawn([](void*, const char* s, double) { return strcmp(s, "Come") == 0 ? -1. : 0.; }) == before);
	EXPECT(drawn([](void*, const char*, double) { return (double) NAN; }) == before);
	// nor one with a digit in it, however like the ink
	const InkGuess hoght[] = { { "hoght", 46 }, { "ho9ht", 61 }, { "noght", 76 } };
	EXPECT(strcmp(ChooseInkGuess(hoght, 3, nullptr, 0, nullptr, Chance, &gAsked, [](void*, const char* s, double) { return strchr(s, '9') != nullptr ? 0.01 : 0.4; }), "ho9ht") != 0);

	// more words like the guesses: only when the two differ, none asks (a ? or !), and the best can be drawn
	static long likes;
	static const char* more;
	likes = 0;
	const InkWordsLike like = [](void*, const InkGuess* near, long count, InkGuess* out, long room)
	{
		likes++;
		EXPECT(count == 3 && room == 3 && near[0].fScore == 0 && near[1].fScore == 0.5 && near[2].fScore == 0 && strcmp(near[2].fText, "cook") == 0);
		out[0] = { more, -6 };
		return 1L;
	};
	auto likely = [&](const char* first, const char* ours, InkWordDistance distance)
	{
		const InkGuess r[] = { { first, 200 }, { "wwk", 300 } }, o[] = { { ours, -4 } };
		return std::string(ChooseInkGuess(r, 2, o, 1, nullptr, Chance, &gAsked, distance, like));
	};
	const InkWordDistance work = [](void*, const char* s, double) { return strcmp(s, "work") == 0 ? 0.05 : 0.6; };
	more = "work";
	EXPECT(likely("wak", "cook", work) == "work" && likes == 1);
	EXPECT(likely("wak", "cook", [](void*, const char*, double) { return 0.3; }) != "work" && likes == 2);		// no more like the ink
	EXPECT(likely("wak", "cook", [](void*, const char*, double) { return -1.; }) != "work" && likes == 2);
	EXPECT(likely("wak", "cook", nullptr) != "work" && likely("cook", "Cook", work) != "work" && likes == 2);
	EXPECT(likely("wak?", "cook", work) != "work" && likely("wak", "cook!", work) != "work" && likes == 2);
	more = "cook";																	// one they have already
	EXPECT(likely("wak", "cook", work) == likely("wak", "cook", nullptr));

	// not asked where Rosetta has a number, or no word
	auto never = [](void*, const char*, double) { EXPECT(!"asked"); return 0.; };
	for (const InkGuess& g : { InkGuess { "4th", 200 }, InkGuess { "come", 900 } })
		ChooseInkGuess(&g, 1, close[1].data(), 3, nullptr, Chance, &gAsked, never);

	if (failures == 0)
		printf("all passed\n");
	return failures != 0;
}
