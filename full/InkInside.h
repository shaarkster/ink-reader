/*
	File:		InkInside.h

	Contains:	what the full-size reader's parts share among themselves; not for
				those who use it.
*/

#ifndef __INKINSIDE_H
#define __INKINSIDE_H

#include "InkReader.h"

#include <stddef.h>
#include <stdint.h>

namespace InkInside		// (so that such plain names meet no others)
{

const long	kInkMoveParts	= 3;

// The ink as short moves, for the writer's own letters (InkLetters.cpp), to be freed: its height is made 1, each
// stroke is cut into steps of a twentieth of that, and a move is how far
// right, how far down, and whether it starts a stroke.  nil when there is
// none, or more than a word could have.
float*		InkMoves(const InkReaderPoint* points, const long* counts, long strokes, long* outFrames);

// Numbers in the files are big-endian; a sum is FNV-1a's, of 64 bits
const uint64_t	kNoSum	= 0xcbf29ce484222325u;
uint32_t	Long(const uint8_t* p);
void		PutLong(uint8_t* p, uint32_t v);
void		PutSum(uint8_t* p, uint64_t v);
uint64_t	Sum(const uint8_t* p, size_t n, uint64_t sum = kNoSum);

// Written whole or not at all, for its owner alone to read ==> whether it was
bool		SaveInkFile(const char* path, const uint8_t* bytes, size_t size);

}

#endif	/* __INKINSIDE_H */
