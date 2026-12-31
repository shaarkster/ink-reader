// The small ink reader: InkReader.h's way of reading in whole numbers alone, its network's weights -1, 0 or 1, for processors with no
// floating point and little memory (docs/in-depth.md). The network stays where it lies, in a package say, and the words in
// the Newton's ROM: only SmallRoom is asked for. 65536 is 1 throughout. The network is made by tools/small_model.py; big-endian. No
// library but memcpy, memset, memcmp and strcmp. Compile with -fwrapv: a damaged network's sums may run over.
#ifndef __SMALLREADER_H
#define __SMALLREADER_H
#include <stdint.h>
#include <stddef.h>
struct WholePoint	{ int32_t fX, fY; };				// any unit, the finer the better: a Newton's tablet has eighths of a pixel; no wider or higher than 2^30
struct WholeWord	{ char fText[72]; int32_t fScore; };	// natural logarithm * 65536, no lower than -32767
// The words: Apple's own lists where they lie in the ROM (US 2.1, 717006), so none are given away. How common a word is comes with them: 1 for
// listed, 2 to 4 for the frequent ones.
enum { kRomLists = 3, kUserList = 3, kWordLists = 4, kMostPlaces = 8 };	// (the last list: the user's own words, or null)
// Two bytes in memory. A Newton's processor has loads and stores of 16 bits, but its memory, made for the ARM 610, takes only bytes and words: such a
// store that is not in the cache spoils what is there. (Apple's ROM has none; build.py lets none through.)
#if defined(__ARMEB__)
template<class T> struct alignas(2) TwoBytes
{
	uint8_t fHigh, fLow;
	TwoBytes() = default;
	inline TwoBytes(const TwoBytes& o)			{ *this = (int32_t) (T) o; }
	inline TwoBytes& operator=(const TwoBytes& o)	{ return *this = (int32_t) (T) o; }
	inline operator T() const					{ const uint8_t* p = &fHigh; __asm__("" : "+r"(p)); return (T) (p[0] << 8 | p[1]); }	// (so that the two are not made one)
	inline TwoBytes& operator=(int32_t v)		{ uint8_t* p = &fHigh; __asm__("" : "+r"(p)); p[0] = (uint8_t) (v >> 8); p[1] = (uint8_t) v; return *this; }
};
typedef TwoBytes<int16_t> Short; typedef TwoBytes<uint16_t> UShort;
#else
typedef int16_t Short; typedef uint16_t UShort;
#endif

struct SmallWords	{ const uint8_t* fLists[kWordLists]; };
const size_t	kRomNeeded = 0x70c21d;		// how much of the ROM is looked at
bool	OpenSmallWords(SmallWords* words, const uint8_t* rom);
						// false: another ROM (every byte of the lists is checked)
// Whether NextPlaces may walk these bytes as the user's list (the Newton's dictionary 31): no byte read outside them, and every walk ends
const size_t	kMostUserList = 32768;		// (the Newton's limit of 1,000 words took 9,532)
bool	CheckUserList(const uint8_t* list, size_t size);
// The places in the lists after one more letter (small, if it has a size): `to` has room for kMostPlaces; from none: the beginning.
// ==> how many; *common: how common the word that ends there is, 0 when none does
long	NextPlaces(const SmallWords* words, const uint32_t* from, long count, char letter, uint32_t* to, int* common, bool asIs = false);
static inline int32_t	WordBonus(int common)	{ return (common - 1) * 98304; }	// 1.5 a class
struct WholeNetwork
{
	long			fLetters, fHidden, fLayers;
	const char*		fAlphabet;
	const uint8_t*	fBytes;			// the first layer
};
bool	OpenWhole(WholeNetwork* net, const uint8_t* bytes, size_t size);
// The ink as curves, some 13 a word: ==> how many, kCurveNumbers each in `rows`; 0 for none, or for more than `most`. `memory` has CurveRoom(room) bytes,
// for a stroke of `room` even points, 50 to the ink's height
enum { kCurveNumbers = 9 };
size_t	CurveRoom(long room);
long	WholeCurves(const WholePoint* points, const long* counts, long strokes, int32_t* rows, long most, void* memory, long room);
size_t	SmallRoom(const WholeNetwork* net, long curves);	// bytes of memory a reading needs
// ==> how many readings, the likeliest first
long	ReadSmall(const WholeNetwork* net, const SmallWords* words, const int32_t* rows, long curves, void* memory, WholeWord* out, long room);
uint32_t	Root32(uint32_t x);		// the whole part of the square root
// The ink as short even moves, 3 numbers each, for the writer's own letters (package/letters.inc) ==> how many; moves nil: only counted. The points are
// changed: scaled to the ink's height
long	WholeMoves(WholePoint* points, const long* counts, long strokes, int32_t* moves, long most);
#endif
