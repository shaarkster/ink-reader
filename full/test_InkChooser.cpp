// Which guess to believe (InkChooser.h): made-up guesses whose answer is plain, and odd ones that must do no harm.
#include "InkChooser.h"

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

	if (failures == 0)
		printf("all passed\n");
	return failures != 0;
}
