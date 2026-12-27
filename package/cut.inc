// Words Rosetta took for one ("wateron"), cut where the gaps are: for join.cpp and newton-re's HostInkReader.cpp, after rules.inc.
// Only what reads very badly whole, and every piece of it well, is cut. Of 430 words of one writer's this cut the 4 that were joined, no other
// (the limits were chosen on those words. "the gas" reads as "these," with e^-4.6; of 3,756 single words by many writers, none that was read right is cut
// under e^-4.5, "asset." under e^-4). kCutWork: how many times the word's own moves may be read in pieces, all together ("for all good" took 2.9;
// "acronym" 4.4, for nothing: 5.6 s)
enum { kCutUnder = -9 * 32768, kPieceChance = 65536, kPieceLetters = 2, kMostCuts = 3, kCutWork = 3, kLeastGap = 4 * 8, kMostStrokes = 40 };

template<class List> static inline bool	CutWorthTrying(const List* w, const char* rosettas, const WholeWord* ours)
						{ return ours[0].fScore < kCutUnder && !Listed(w, rosettas); }

struct Cutting
{
	const WholePoint* fPoints; const long* fCounts; long fStrokes; WholePoint* fRoom; WholeWord* fCut;
	int32_t fLeft[kMostStrokes], fAt[kMostCuts + 2]; long fCuts;	// a gap is known by the left of what comes after it
	bool fHopeless[kMostCuts + 1];
	long fSizes[kMostStrokes]; WholeWord fPiece;		// the piece being read (here, not on the stack once a cut)
};

// What begins from the gap `from` on (0: the start), its first `had` letters read before: the longest piece that reads well, and the rest so, too.
// ==> whether all of it does
template<class Read> static bool
CutFrom(Cutting* c, long from, long had, Read& read)
{
	char* text = c->fCut->fText;
	for (long to = c->fCuts + 1; to > from; to--)
	{
		if ((from == 0 && to > c->fCuts) || (to <= c->fCuts && c->fHopeless[to])) continue;		// (the whole was read before)
		long some = 0; WholePoint* q = c->fRoom; const WholePoint* p = c->fPoints; const WholeWord& piece = c->fPiece;
		for (long s = 0; s < c->fStrokes; p += c->fCounts[s++])
			if (c->fLeft[s] >= c->fAt[from] && c->fLeft[s] < c->fAt[to])
			{
				for (long j = 0; j < c->fCounts[s]; j++) *q++ = p[j];
				c->fSizes[some++] = c->fCounts[s];
			}
		if (some == 0 || !read(c->fRoom, c->fSizes, some, &c->fPiece) || piece.fScore < kPieceChance || !IsWord(piece.fText, kPieceLetters)) continue;
		const long size = Size(piece.fText);
		if (had + size + 2 > (long) sizeof(piece.fText)) continue;
		for (long j = 0; j < size; j++) text[had + j] = piece.fText[j];
		text[had + size] = to > c->fCuts ? 0 : ' ';
		if (to > c->fCuts || CutFrom(c, to, had + size + 1, read)) return true;
	}
	c->fHopeless[from] = true;
	return false;
}

// points in eighths of a pixel, the strokes one after the other; room for as many points again; read(points, counts, strokes, word) ==> whether
// `word` is what the piece says. ==> whether `cut` is the words, with spaces between; if not, its text is empty
template<class Read> static bool
Cut(const WholePoint* points, const long* counts, long strokes, WholePoint* room, WholeWord* cut, Read read)
{
	cut->fText[0] = 0; cut->fScore = 0;
	if (strokes < 2 || strokes > kMostStrokes) return false;
	Cutting c;
	c.fPoints = points; c.fCounts = counts; c.fStrokes = strokes; c.fRoom = room; c.fCut = cut; c.fCuts = 0;
	for (long i = 0; i <= kMostCuts; i++) c.fHopeless[i] = false;
	int32_t* const left = c.fLeft; int32_t* const at = c.fAt + 1;
	int32_t right[kMostStrokes], wide[kMostCuts], top = points[0].fY, foot = top;
	const WholePoint* p = points;
	for (long i = 0; i < strokes; i++)
	{
		left[i] = right[i] = p->fX;
		for (long j = 0; j < counts[i]; j++, p++)
		{
			if (p->fX < left[i]) left[i] = p->fX;
			if (p->fX > right[i]) right[i] = p->fX;
			if (p->fY < top) top = p->fY;
			if (p->fY > foot) foot = p->fY;
		}
	}
	// the widest gaps
	int32_t least = (foot - top) * 5 >> 5; long& cuts = c.fCuts;
	if (least < kLeastGap) least = kLeastGap;
	for (long i = 0; i < strokes; i++)
	{
		int32_t before = INT32_MIN; bool known = false;
		for (long j = 0; j < strokes; j++) if (left[j] < left[i] && right[j] > before) before = right[j];
		for (long j = 0; j < cuts; j++) known = known || at[j] == left[i];
		if (known || before == INT32_MIN || left[i] - before < least) continue;
		long k = cuts < kMostCuts ? cuts++ : kMostCuts;
		if (k == kMostCuts)
		{
			k = 0;
			for (long j = 1; j < kMostCuts; j++) if (wide[j] < wide[k]) k = j;
			if (wide[k] >= left[i] - before) continue;
		}
		wide[k] = left[i] - before; at[k] = left[i];
	}
	if (cuts == 0) return false;
	for (long i = 1; i < cuts; i++)
		for (long j = i; j > 0 && at[j] < at[j - 1]; j--) { const int32_t a = at[j]; at[j] = at[j - 1]; at[j - 1] = a; }
	c.fAt[0] = INT32_MIN; at[cuts] = INT32_MAX;
	if (CutFrom(&c, 0, 0, read)) return true;
	cut->fText[0] = 0;
	return false;
}
