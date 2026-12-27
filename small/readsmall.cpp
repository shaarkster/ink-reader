// readsmall: the small ink reader (SmallReader.h) on files of strokes.
//
//   readsmall small-model.bin rom.bin file.strokes...		the Newton's words: the US 2.1 ROM (717006), 8 MB, as newton-re's extract_rom.py makes it
//   readsmall small-model.bin words.tsv file.strokes...	your own: the list readink takes, with no bonus but 0, 1.5, 3 and 4.5 (WordLists.h)
//
// A .strokes file is readink's. Prints "name<TAB>reading<TAB>score<TAB>curves<TAB>ms" for each, and at the end the most memory used.
// ALL=1: every reading, "word/score". UNIT (8): how many whole numbers a unit of the files becomes; a Newton's own are eighths of a pixel.
// (The only decimals are here, reading the files.)
#include "WordLists.h"
#include <chrono>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
using std::vector; using std::string;
static string All(const char* path) { string s; FILE* f = fopen(path, "rb"); if (f == nullptr) { perror(path); exit(1); } char b[65536]; size_t n; while ((n = fread(b, 1, sizeof(b), f)) > 0) s.append(b, n); fclose(f); return s; }
int main(int argc, char** argv)
{
	if (argc < 3) { fprintf(stderr, "readsmall small-model.bin rom.bin|words.tsv file.strokes...\n"); return 2; }
	const double unit = getenv("UNIT") != nullptr ? atof(getenv("UNIT")) : 8;
	string net = All(argv[1]), list = All(argv[2]); WholeNetwork n;
	if (!OpenWhole(&n, (const uint8_t*) net.data(), net.size())) { printf("no network\n"); return 1; }
	SmallWords words; std::map<string, int> listed, frequent; const char* why = "";
	const bool isText = list.find('\0') == string::npos;		// (a ROM is full of zeros)
	if (!isText && (list.size() < kRomNeeded || !OpenSmallWords(&words, (const uint8_t*) list.data()))) { printf("not the US 2.1 ROM (717006), nor a word list\n"); return 1; }
	const long wrong = isText ? WordsOfText(list, &listed, &frequent, &why) : 0;
	if (wrong != 0) { printf("%s, line %ld: %s\n", argv[2], wrong, why); return 1; }
	const WordLists own(listed, {}, frequent);
	if (isText) words = own.fWords;
	size_t most = 0;
	auto now = [] { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); };
	for (int a = 3; a < argc; a++)
	{
		string s = All(argv[a]); vector<WholePoint> p; vector<long> counts; float x, y, ms; int flag;
		for (const char* l = s.c_str(); l != nullptr && *l != 0; l = strchr(l, '\n') != nullptr ? strchr(l, '\n') + 1 : nullptr)
			if (sscanf(l, "%f %f %f %d", &x, &y, &ms, &flag) == 4) { if (flag == 0) counts.push_back(0); if (counts.empty()) continue; p.push_back({ (int32_t) lround(x * unit), (int32_t) lround(y * unit) }); counts.back()++; }
		const double t = now(); const long kMost = 1000, kEven = 4000; vector<int32_t> rows(kMost * kCurveNumbers); vector<int64_t> even(CurveRoom(kEven) / 8 + 1); WholeWord out[5];
		const long curves = WholeCurves(p.data(), counts.data(), (long) counts.size(), rows.data(), kMost, even.data(), kEven); long found = 0;
		if (curves > 0) { const size_t size = SmallRoom(&n, curves); if (size > most) most = size; void* m = malloc(size); found = ReadSmall(&n, &words, rows.data(), curves, m, out, 5); free(m); }
		if (getenv("ALL") != nullptr) { printf("%s", argv[a]); for (long i = 0; i < found; i++) printf("\t%s/%.3f", out[i].fText, out[i].fScore / 65536.); printf("\n"); continue; }		// ALL=1: every guess
		printf("%s\t%s\t%.4f\t%ld\t%.2f\n", argv[a], found > 0 ? out[0].fText : "", found > 0 ? out[0].fScore / 65536. : 0, curves, now() - t);
	}
	fprintf(stderr, "most memory %zu, for none %zu\n", most, SmallRoom(&n, 0));
}
