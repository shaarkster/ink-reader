// What the self-test (selftest.inc) must find, for build.py, which compiles this for the computer it runs on, from the sources the package is
// made of: selftest NETWORK ==> the sum, and the guesses
#include "../small/SmallReader.h"
#include <stdio.h>
#include <string.h>
#include "selftest.inc"

int
main(int argc, char** argv)
{
	static uint8_t network[1 << 20];
	static uint64_t room[1 << 17];
	static int32_t rows[128 * kCurveNumbers];
	FILE* f = argc == 2 ? fopen(argv[1], "rb") : nullptr;
	const size_t size = f != nullptr ? fread(network, 1, sizeof(network), f) : 0;
	WholeNetwork net;
	if (!OpenWhole(&net, network, size)) return fputs("selftest: no network\n", stderr), 1;
	SmallWords words;
	TestWords(&words);
	WholePoint points[kTestPoints];
	long counts[kTestStrokes], strokes = TestInk(points, counts);
	// (twice, over memory filled differently: the answer must not hang on what was there)
	uint32_t sum[2];
	WholeWord out[kTestGuesses];
	long n = 0;
	for (int i = 0; i < 2; i++)
	{
		memset(room, i == 0 ? 0 : 0xa5, sizeof(room));
		if (CurveRoom(2048) > sizeof(room)) return 1;
		const long curves = WholeCurves(points, counts, strokes, rows, 128, room, 2048);
		if (curves < 1 || SmallRoom(&net, curves) > sizeof(room)) return fputs("selftest: no curves\n", stderr), 1;
		n = ReadSmall(&net, &words, rows, curves, room, out, kTestGuesses);
		sum[i] = TestSum(out, n);
	}
	if (n < 1) return fputs("selftest: the network reads nothing of the test word (is it a real one?)\n", stderr), 1;
	if (sum[0] != sum[1]) return fputs("selftest: the answer changes with what was in memory\n", stderr), 1;
	printf("%08x", sum[0]);
	for (long i = 0; i < n; i++) printf("  %s %.2f", out[i].fText, out[i].fScore / 65536.);
	printf("\n");
	return 0;
}
