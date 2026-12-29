// The small reader and the comparison with the writer's letters (package/letters.inc) with a made-up network, words and ink ==> a line of sums
// of all the answers. run_tests.py compiles this for this computer and, as the package is, for a Newton's processor, runs that in qemu, and
// wants the same line: a compiler's mistake for ARM shows nowhere else. Freestanding: no library but package/runtime.inc.
#include "SmallReader.h"
typedef uint8_t Byte;
#ifdef __arm__
extern "C" { void* memcpy(void*, const void*, size_t); void* memset(void*, int, size_t); int memcmp(const void*, const void*, size_t); int strcmp(const char*, const char*); }
#include "../package/runtime.inc"
// (the board's serial port; then semihosting's end)
__asm__(".section .start,\"ax\"\n.global _start\n_start: ldr sp, =0x7000000\n bl Run\n ldr r2, =0x101F1000\n2: ldrb r1, [r0], #1\n cmp r1, #0\n strne r1, [r2]\n bne 2b\n mov r0, #0x18\n ldr r1, =0x20026\n svc 0x123456\n1: b 1b\n.ltorg\n.text\n");
#else
#include <stdio.h>
#include <string.h>
#endif
#pragma clang diagnostic ignored "-Wunused-function"
#include "../package/letters.inc"
#include "../package/selftest.inc"

static uint32_t gSeed = 1;
static uint32_t		Any(uint32_t below)		{ gSeed ^= gSeed << 13; gSeed ^= gSeed >> 17; gSeed ^= gSeed << 5; return (uint32_t) ((uint64_t) gSeed * below >> 32); }
static void			Add(uint32_t* sum, uint32_t v)	{ *sum = *sum * 33 + v; }

static uint8_t*
PutLong(uint8_t* p, int32_t v)
{
	for (int shift = 24; shift >= 0; shift -= 8)
		*p++ = (uint8_t) ((uint32_t) v >> shift);
	return p;
}

// ==> its end. As tools/small_model.py writes it, its weights by chance
static uint8_t*
MakeNetwork(uint8_t* p, int letters, int hidden, int layers)
{
	memcpy(p, "NINK", 4);
	p += 4;
	const int head[] = { 6, letters, hidden, layers, kCurveNumbers };
	for (int v : head)
		p = PutLong(p, v);
	for (int i = 0; i < (letters + 3) / 4 * 4; i++)			// (each letter once: the reader counts on it)
	{
		int c = i < 4 ? "oxOX"[i] : '!' + i - 4;
		if (i >= 4 && c >= 'O') c++;
		if (i >= 4 && c >= 'X') c++;
		*p++ = (uint8_t) (i < letters ? c : 0);
	}
	const int wide = 4 * hidden;
	for (int way = 0; way < 2 * layers; way++)
	{
		if (way < 2)
			for (int i = 0; i < wide * kCurveNumbers; i++)
				*p++ = (uint8_t) Any(256);
		for (int i = wide * ((way < 2 ? 0 : (2 * hidden + 4) / 5) + (hidden + 4) / 5); i > 0; i--)
			*p++ = (uint8_t) Any(243);
		for (int i = 0; i < 2 * wide; i++)
			*p++ = (uint8_t) Any(way < 2 && i < wide ? 64 : 48), *p++ = (uint8_t) Any(256);
		for (int i = 0; i < wide; i++)
			p = PutLong(p, (int32_t) Any(1 << 17) - (1 << 16));
	}
	for (int i = 0; i < 2 * hidden * (letters + 1); i++)
		*p++ = (uint8_t) Any(256);
	for (int i = 0; i <= letters; i++)
		p = PutLong(p, (int32_t) Any(1 << 18));
	for (int i = 0; i <= letters; i++)
		p = PutLong(p, i < 5 ? 1 << 17 : (int32_t) Any(1 << 17) - (1 << 17));
	return p;
}

static uint64_t gRoom[1 << 16];

extern "C" const char*
Run()
{
	static char line[96];
	static uint8_t network[1 << 17], tree[2 + 60 * 16];
	static WholePoint points[8 * 40];
	static int32_t rows[2][3 * 400];
	static Step steps[2][400];
	static UShort roots[kRoots];
	// the words: any 60 of O, X, o and x, each with an A before it, in the order of their bytes (as in test_SmallReader.cpp)
	uint8_t* t = tree;
	*t++ = 'a', *t++ = 7;
	for (int level = 0; level < 60; level++)
		for (int i = 0; i < 4; i++)
			*t++ = (uint8_t) "OXox"[i], *t++ = i == 3 ? 0x10 : 0x52, *t++ = 'A', *t++ = (uint8_t) (level == 59 ? 0x20 : 0x60 | 4 * (3 - i));
	const SmallWords words = { { tree, tree, tree } };
	for (uint32_t i = 0, root = 0; i < kRoots; i++)
	{
		while (root * root < (i * 16 + 8) * 256) root++;
		roots[i] = (uint16_t) root;
	}
	uint32_t sums[6] = {};			// networks and readings, curves, texts and scores, moves, comparisons, the self-test
	const struct { int fLetters, fHidden, fLayers; } sizes[] = { { 79, 64, 3 }, { 78, 33, 2 }, { 5, 6, 1 } };
	for (const auto& size : sizes)
	{
		const size_t bytes = (size_t) (MakeNetwork(network, size.fLetters, size.fHidden, size.fLayers) - network);
		WholeNetwork net;
		Add(sums, OpenWhole(&net, network, bytes - 1));
		if (!OpenWhole(&net, network, bytes))
			return "its own network refused\n";
		long moves[2] = {};
		for (int ink = 0; ink < 8; ink++)
		{
			long counts[8], strokes = 1 + (long) Any(ink < 6 ? 5 : 8);
			const int32_t scale = 1 << Any(12);
			WholePoint at = { 0, 0 }, *p = points;
			for (long s = 0; s < strokes; s++)
			{
				counts[s] = 1 + (long) Any(40);
				at.fX += scale * (int32_t) Any(40), at.fY = scale * (int32_t) Any(100);
				int32_t dx = 0, dy = 0;
				for (long k = 0; k < counts[s]; k++, at.fX += scale * dx, at.fY += scale * dy)
					*p++ = at, dx += (int32_t) Any(9) - 4, dy += (int32_t) Any(9) - 4;
			}
			int32_t* curves = (int32_t*) gRoom;
			const long n = WholeCurves(points, counts, strokes, curves, 128, gRoom + 128 * kCurveNumbers / 2, 2048);
			for (long i = 0; i < n * kCurveNumbers; i++)
				Add(sums + 1, (uint32_t) curves[i]);
			WholeWord out[5];
			const long found = n == 0 ? 0 : ReadSmall(&net, &words, curves, n, gRoom + 128 * kCurveNumbers / 2, out, 5);
			Add(sums, (uint32_t) (n * 8 + found));
			for (long i = 0; i < found; i++)
			{
				for (const char* c = out[i].fText; *c != 0; c++)
					Add(sums + 2, (uint8_t) *c);
				Add(sums + 2, (uint32_t) out[i].fScore);
			}
			const int one = ink & 1;
			moves[one] = WholeMoves(points, counts, strokes, rows[one], 400);
			for (long i = 0; i < 3 * moves[one]; i++)
				Add(sums + 3, (uint32_t) rows[one][i]);
			MakeSteps(rows[one], moves[one], steps[one]);
			if (moves[0] > 0 && moves[1] > 0)
			{
				const int32_t far = Between(steps[0], moves[0], steps[1], moves[1], (int32_t*) gRoom, roots, kTooFar);
				Add(sums + 4, (uint32_t) far);
				Add(sums + 4, (uint32_t) Between(steps[0], moves[0], steps[1], moves[1], (int32_t*) gRoom, roots, far - 1));
			}
		}
	}
	// the self-test, as build.py's computer and the Newton each work it out, with the last network
	{
		WholeNetwork net;
		const size_t bytes = (size_t) (MakeNetwork(network, 79, 64, 3) - network);
		OpenWhole(&net, network, bytes);
		SmallWords test;
		TestWords(&test);
		long counts[kTestStrokes];
		const long strokes = TestInk(points, counts);
		int32_t* curves = (int32_t*) gRoom;
		const long n = WholeCurves(points, counts, strokes, curves, 128, gRoom + 128 * kCurveNumbers / 2, 2048);
		WholeWord out[kTestGuesses];
		const long found = ReadSmall(&net, &test, curves, n, gRoom + 128 * kCurveNumbers / 2, out, kTestGuesses);
		sums[5] = TestSum(out, found);
	}
	char* c = line;
	for (uint32_t sum : sums)
	{
		for (int shift = 28; shift >= 0; shift -= 4)
			*c++ = "0123456789abcdef"[sum >> shift & 15];
		*c++ = ' ';
	}
	c[-1] = '\n';
	return line;
}

#ifndef __arm__
int main()		{ fputs(Run(), stdout); return 0; }
#endif
