// The small ink reader: InkReader.h's way of reading in whole numbers alone, its network's weights -1, 0 or 1, for processors with no
// floating point and little memory (docs/in-depth.md). The network and the words stay where they lie, in a package say: only SmallRoom
// is asked for. 65536 is 1 throughout. The network is made by tools/small_model.py, the word list by tools/small_words.py; both are
// big-endian. No library but memcpy, memset, memcmp and strcmp. Compile with -fwrapv: a damaged network's sums may run over.
#ifndef __SMALLREADER_H
#define __SMALLREADER_H
#include <stdint.h>
#include <stddef.h>
struct WholePoint	{ int32_t fX, fY; };				// any unit, the finer the better: a Newton's tablet has eighths of a pixel; no wider or higher than 2^30
struct WholeWord	{ char fText[72]; int32_t fScore; };	// natural logarithm * 65536, no lower than -32767
struct SmallWords	{ const uint8_t* fEntries; long fCount; int32_t fBonus[16]; };	// in memory
bool	OpenSmallWords(SmallWords* words, const uint8_t* bytes, size_t size);
struct WholeNetwork
{
	long			fLetters, fHidden, fLayers;
	const char*		fAlphabet;
	const uint8_t*	fBytes;			// the first layer
};
bool	OpenWhole(WholeNetwork* net, const uint8_t* bytes, size_t size);
size_t	SmallRoom(const WholeNetwork* net, long moves);	// bytes of memory a reading needs
long	WholeMoves(const WholePoint* points, const long* counts, long strokes, int32_t* moves, long most);	// ==> how many; moves nil: only counted
// ==> how many readings, the likeliest first
long	ReadSmall(const WholeNetwork* net, const SmallWords* words, const int32_t* moves, long frames, void* memory, WholeWord* out, long room);
#endif
