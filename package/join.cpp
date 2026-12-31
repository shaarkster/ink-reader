// The package Ink Reader: Apple's Rosetta reads a word, the small ink reader (../small/SmallReader.cpp) reads the same strokes, and the
// likelier word goes first; everything else is Rosetta's as before. For Newtons whose ROM is the US 2.1 (717006): checked, or nothing is done.
//
// How: Rosetta hands each word's guesses over through one pointer (gRosCallBack, and the copy the engine took of it when it woke). Hook() goes
// in there: guesses in, guesses with ours before them out, to the ROM's RosRecCheckWords. What it needs to remember is in a Join, found from
// anywhere because it stands in front of Rosetta's object (whose +4, TProtocol::Become's, leads to it; PassTable sends every call on). No code
// is put in RAM: the StrongARM's caches would not notice.
//   Install(network, words) ==> 1, 2 (was in place) or a refusal, under 0; Remove() ==> 1, 0 (was not) or a refusal
//   Before Install changes anything it reads a made-up word (selftest.inc): -7, the answer is not the known one; -8, no memory to try
//   Seen(n, text), in a trial's build alone (TRIAL) ==> how many words so far; in the 128 bytes of `text` the nth's "Rosetta's<0>", at 40 ours,
//   at 80 the one chosen, at 120 what became of it (kLeft...) and the strokes with, from bit 16, the sixtieths it took, 32 bits each
//   UseWords(on), unless built without (USER_WORDS): whether the Personal Word List is read, where it lies, for each word ==> 1, or a refusal
//   UseLetters(letters) and Stroke(unit, left, top, side, letter), unless built without (LETTERS): the writer's own, to choose by (letters.inc)
//   LogWords(how, out): for finding out why a word was misread, each word's guesses and strokes are held until the script has put them in its
//   soup, where tools/thenlog.py finds them. how: 1 begins, 0 ends, 2 ==> the bytes of the oldest one held, 3 hands it over in `out`; ==> 1 (a
//   log), 0 (none) or a refusal
// What cannot be read (no memory, too long, not a field for words) is left as Rosetta has it, and so is a password (WritingPassword): that is not
// logged or remembered either.
#include "../small/SmallReader.h"
typedef uint32_t Word; typedef int32_t Ref; typedef uint8_t Byte; typedef UShort UniChar;
struct RefHandle { Ref ref; Word stackPos; }; typedef RefHandle* const& RefArg;
#ifdef USER_WORDS
// The ROM's list of dictionaries (gDictList, a TDArray of 8 bytes an entry, a Handle to the dictionary first), as InitDictionaries__Fv makes it,
// and the dictionary's block, as FGetDictionaryData reads it: its id, the Handle of its bytes, where they begin and end
enum : Word { kDictList = 0x0c10162c, kListEach = 8, kListCount = 0xc, kListData = 0x1c, kEntry = 8, kMostDicts = 256,
	kDictID = 4, kDictData = 8, kDictStart = 0xc, kDictEnd = 0x10, kUsersID = 31 };
#endif
#define HIDDEN extern "C" __attribute__((visibility("hidden")))

// The ROM's: these by their addresses in the US 2.1 ...
enum : Word { kCallBack = 0x0c10195c, kRosRecognizer = 0x0c10194c, kRosCheckWords = 0x01b77bb4, kRosTable = 0x00388d44,
	kRootView = 0x0c101934, kCaretView = 0x68, kViewId = 4, kViewParent = 0x1c, kDummyChar = 0x0045c141, kNil = 2,		// (a symbol, and nil, as the script has them)
	kStrokeFromRef = 0x001ea338,
	kEngineCallBack = 0x1c8, kEngineArea = 0x1f4 };			// (in the engine's own block, whose address is the word after gRosCallBack)
// ... and these by their places in the public jump table, the same in every 2.x
enum : Word { kBinaryData = 0x828, kLength = 0x978, kDisposPtr = 0x1780, kGetHeap = 0x17b8, kSetHeap = 0x184c, kNewPtr = 0x180c, kLockedBinaryPtr = 0x29bc,
	kUnlockRefArg = 0x2b54, kGetPartialGroup = 0x2d10, kGetSamplePtAddress = 0x2d14, kGetSub = 0x2d34, kSampleX = 0x2d60, kSampleY = 0x2d64,
	kStrokeSize = 0x2d68, kSubCount = 0x2d74, kTicks = 0x1fec, kGetVar = 0xc24, kGetSampleOf = 0x2d18, kStrokeSizeOf = 0x2d6c };
template<class R, class... A> static inline R Rom(Word place, A... a) { return ((R (*)(A...)) (0x01800000 + place))(a...); }
static inline Ref MakeInt(int32_t v) { return (Ref) ((Word) v << 2); }

enum { kMark = 0x4a4f494e, kSeen = 8, kMostPoints = 3000, kMostMoves = 400, kMostCurves = 128, kMostEven = 2048, kMost = 10,
	kMostTicks = 12 };				// for comparing with the letters, in sixtieths: then what is not compared yet is left out
enum { kNotDone, kLeft, kAgreed, kChanged, kNoRoom, kNotRead, kSure, kRescued, kCut };	// what became of a word
enum : Word { kAreaWords = 0x4e0, kAreaNoWords = 0x1001 };		// (RosRecognizer.cpp's AreaTakesWords)

struct Told { char fRosetta[40], fOurs[40], fChosen[40]; Word fWhat, fStrokes; };	// (fStrokes: from bit 16 on, the time we took, in sixtieths)
enum : Word { kRecord = 0x574f5244, kLogSize = 8192, kMostRecord = 3400 };	// (words; kLogSize a power of two)
struct Log { Word fAt, fTaken, fWord[kLogSize]; };				// a ring: written up to fAt, handed over up to fTaken
#ifdef LETTERS
#include "letters.inc"
#else
struct Comparing { int32_t* fMoves; };
enum { kTooFar = 1 };		// (never asked)
#endif
struct Join
{
	Word		fFirst;			// Rosetta's object's first five, but ...
	Join*		fSelf;
	const Word*	fTable;			// ... PassTable
	Word		fMonitor, fDomain;
	Word*		fRosetta;		// +0x14  where PassTable sends the calls
	Word		fMark, fHeap, fCalls;
	Log*		fLog;
	Word		fInside;		// the view of the last word, by its serial number, if the next one there is inside its sentence
	WholeNetwork fNetwork;
	SmallWords	fWords;
#ifdef USER_WORDS
	Word		fUseList, fList, fListSize;	// whether wanted; for the word being read, its block's Handle (0: none) and checked size
#endif
#ifdef LETTERS
	Letters		fLetters;
#endif
#ifdef TRIAL
	Told		fTold[kSeen];
#endif
};

HIDDEN const Word PassTable[];
#define PASS(n)	"Pass" #n ": ldr r0, [r0, #0x14]\n ldr ip, [r0, #8]\n add pc, ip, #0x" #n "\n"
#define GO(n)	" b Pass" #n "\n"
#define ALL(X)	X(4) X(8) X(c) X(10) X(14) X(18) X(1c) X(20) X(24) X(28) X(2c) X(30) X(34) X(38) X(3c) X(40) X(44) X(48) X(4c)
__asm__(".text\n .align 2\n" ALL(PASS) ".globl PassTable\n .hidden PassTable\nPassTable: .word 0\n" ALL(GO));

static inline bool Ram(Word p) { return (p & 3) == 0 && p >= 0x0c000000 && p < 0x10000000; }
static inline Word At(Word p) { return *(const volatile Word*) p; }

static Join*
There()
{
	const Word object = At(kRosRecognizer), j = Ram(object) ? At(object + 4) : 0;
	return Ram(j) && ((Join*) j)->fTable == PassTable && ((Join*) j)->fMark == kMark ? (Join*) j : nullptr;
}

static bool
HandOver(Word from, Word to)
{
	const Word engine = At(kCallBack + 4);			// (none while it sleeps)
	if (At(kCallBack) != from || (engine != 0 && (!Ram(engine) || At(engine + kEngineCallBack) != from)))
		return false;
	if (engine != 0)
		*(Word*) (engine + kEngineCallBack) = to;
	*(Word*) kCallBack = to;
	return true;
}


#include "choose.inc"
#include "cut.inc"
#include "inside.inc"
#include "runtime.inc"


/*---- the user's own words ----*/

#ifdef USER_WORDS
// The list's bytes where they lie now, or nullptr. An allocation may move them: so no address is kept past one (TakeList)
static const Byte*
ListBytes(Word handle, Word* size)
{
	const Word block = At(handle);
	if (!Ram(block)) return nullptr;
	const Word data = At(block + kDictData), n = At(block + kDictEnd) - At(block + kDictStart);
	if (!Ram(data) || !Ram(At(data)) || n > kMostUserList) return nullptr;
	*size = n;
	return (const Byte*) At(data);
}

// Before every walk that follows an allocation: the checked list's address again (none: nothing to do, as in the self-test)
static void
TakeList(Join* j)
{
	if (j->fList == 0) return;
	Word size = 0;
	const Byte* bytes = ListBytes(j->fList, &size);
	j->fWords.fLists[kUserList] = size == j->fListSize ? bytes : nullptr;
}

// Once a word: dictionary 31 found by its id, and checked whole; anything not as expected: no list for this word
static void
BeginList(Join* j)
{
	j->fList = 0;
	j->fWords.fLists[kUserList] = nullptr;
	if (j->fUseList == 0) return;
	const Word list = At(kDictList);
	if (!Ram(list) || At(list + kListEach) != kEntry) return;
	const Word count = At(list + kListCount), data = At(list + kListData);
	if (count > kMostDicts || !Ram(data) || !Ram(At(data))) return;
	for (Word i = 0; i < count; i++)
	{
		const Word handle = At(At(data) + kEntry * i);
		if (!Ram(handle) || !Ram(At(handle)) || At(At(handle) + kDictID) != kUsersID) continue;
		Word size = 0;
		const Byte* bytes = ListBytes(handle, &size);
		if (bytes == nullptr || !CheckUserList(bytes, size)) return;
		j->fList = handle; j->fListSize = size;
		j->fWords.fLists[kUserList] = bytes;
		return;
	}
}

static void
EndList(Join* j)		// (between words no address of it is kept)
{
	j->fList = 0;
	j->fWords.fLists[kUserList] = nullptr;
}
#else
static inline void TakeList(Join*) {}
static inline void BeginList(Join*) {}
static inline void EndList(Join*) {}
#endif


/*---- reading ----*/

// ==> the word's strokes, no more than *strokes, or 0
static Word
Group(Word self, Word* strokes)
{
	Byte found = 0;
	Word group = Rom<Word>(kGetPartialGroup, self, &found);
	if (found == 0) group = At(self + 0x14);			// a word read again
	if (!Ram(group)) return 0;
	const Word subs = Rom<Word>(kSubCount, self, group);
	if (*strokes > subs) *strokes = subs;
	return *strokes < 1 || *strokes > kMostStrokes ? 0 : group;
}

// Whether the caret is in a line that hides its text (the ROM's blindEntryLine, or one made from it: it has a `dummyChar`). Ink on such a line
// never comes here: it only puts the caret there; but what is written elsewhere may be meant for it
static bool
WritingPassword(Word view)
{
	if (!Ram(view)) return false;
	RefHandle slot = { (Ref) kDummyChar, 0 }; RefHandle* const s = &slot;
	return (Word) Rom<Ref>(kGetVar, view, &s) != kNil;
}

// `most`: the curves that may be read, less these afterwards
static long
ReadPoints(Join* join, const WholePoint* points, const long* counts, long strokes, WholeWord* ours, long room, long* most, Word* what)
{
	*what = kNoRoom;
	int32_t* rows = Rom<int32_t*>(kNewPtr, (Word) kMostCurves * kCurveNumbers * 4);
	void* memory = rows != nullptr ? Rom<void*>(kNewPtr, (Word) CurveRoom(kMostEven)) : nullptr;
	long n = 0, curves = 0;
	if (memory != nullptr)
	{
		curves = WholeCurves(points, counts, strokes, rows, *most < kMostCurves ? *most : kMostCurves, memory, kMostEven);
		Rom<void>(kDisposPtr, memory);
		if (curves == 0) *what = kNotRead;
		*most -= curves;
	}
	if (curves > 0 && (memory = Rom<void*>(kNewPtr, (Word) SmallRoom(&join->fNetwork, curves))) != nullptr)
	{
		*what = kNotRead;
		TakeList(join);
		n = ReadSmall(&join->fNetwork, &join->fWords, rows, curves, memory, ours, room);
		Rom<void>(kDisposPtr, memory);
	}
	if (rows != nullptr) Rom<void>(kDisposPtr, rows);
	TakeList(join);			// (the pieces and the choice walk it after this)
	return n;
}

// `rosettas`: its first guess; `cut`: the words, if this was several (or no text); `c`: ready if the writer's letters are known, its fMoves then to be let go
static long
ReadStrokes(Join* join, Word self, Word strokes, const char* rosettas, WholeWord* ours, WholeWord* cut, Heights* heights, Word* what, Comparing* c)
{
	*what = kNotRead;
	const Word group = Group(self, &strokes);
	if (group == 0) return 0;
	long counts[kMostStrokes], total = 0;
	for (Word i = 0; i < strokes; i++)
	{
		const Word stroke = Rom<Word>(kGetSub, self, group, i);
		if (!Ram(stroke)) return 0;
		counts[i] = Rom<long>(kStrokeSize, self, stroke);
		if (counts[i] < 1 || counts[i] > kMostPoints || (total += counts[i]) > kMostPoints) return 0;
	}
	*what = kNoRoom;
	const Word heap = Rom<Word>(kGetHeap);				// (the engine's is current, and small)
	Rom<void>(kSetHeap, join->fHeap);
	WholePoint* points = Rom<WholePoint*>(kNewPtr, (Word) total * (Word) sizeof(WholePoint));
	long n = 0;
	if (points != nullptr)
	{
		WholePoint* p = points;
		for (Word i = 0; i < strokes; i++)
		{
			const Word stroke = Rom<Word>(kGetSub, self, group, i);
			for (long j = 0; j < counts[i]; j++, p++)
			{
				const Word at = Rom<Word>(kGetSamplePtAddress, self, stroke, (Word) j);
				p->fX = Rom<int32_t>(kSampleX, self, at) >> 13;		// 16.16 to eighths
				p->fY = Rom<int32_t>(kSampleY, self, at) >> 13;
			}
		}
		long most = kMostCurves;
		n = ReadPoints(join, points, counts, (long) strokes, ours, kOurs, &most, what);
		*heights = MeasureHeights(points, counts, (long) strokes);
		WholePoint* room = nullptr;
		if (n > 0 && cut != nullptr && CutWorthTrying(&join->fWords, rosettas, ours) && (room = Rom<WholePoint*>(kNewPtr, (Word) total * (Word) sizeof(WholePoint))) != nullptr)
		{
			Word piece;
			most = (kMostCurves - most) * kCutWork;
			Cut(points, counts, (long) strokes, room, cut, [&](const WholePoint* p, const long* sizes, long some, WholeWord* word) {
				return ReadPoints(join, p, sizes, some, word, 1, &most, &piece) > 0; });
			Rom<void>(kDisposPtr, room);
		}
#ifdef LETTERS
		// (last: the pieces above are read before it takes its room)
		int32_t* moves = c != nullptr && n > 0 && join->fLetters.fSize > 0 && (cut == nullptr || cut->fText[0] == 0) ? Rom<int32_t*>(kNewPtr, (Word) kMostMoves * 12) : nullptr;
		if (moves != nullptr)
		{
			const long frames = WholeMoves(points, counts, (long) strokes, moves, kMostMoves);
			void* memory = frames > 0 ? Rom<void*>(kNewPtr, (Word) ComparingRoom(frames, kMostMoves)) : nullptr;
			if (memory != nullptr) BeginComparing(c, &join->fLetters, moves, frames, kMostMoves, memory);
			Rom<void>(kDisposPtr, moves);
		}
#else
		(void) c;
#endif
		Rom<void>(kDisposPtr, points);
	}
	Rom<void>(kSetHeap, heap);
	return n;
}

static void
Tell(char* to, const char* s)
{
	long n = 0;
	while (n < 39 && s[n] != 0) to[n] = s[n], n++;
	to[n] = 0;
}

static void Put(Log* log, Word w) { log->fWord[log->fAt++ & (kLogSize - 1)] = w; }

static void
PutText(Log* log, const char* s)
{
	bool more = true;
	for (int n = 0; more; n++)			// 71 letters at most
	{
		Word w = 0;
		for (int i = 0; i < 4; i++) { if (n == 17 && i == 3) more = false; w = w << 8 | (more ? (Byte) *s : 0); if (*s != 0) s++; else more = false; }
		Put(log, w);
	}
}

// kRecord, the record's length in words, which word it is, when (the script's), fWhat, fStrokes, the numbers of Rosetta's guesses, of ours and of
// points; the word chosen; each guess, its score and text; the points: x and y in eighths, 15 and 16 bits, the top bit where a stroke begins
static void
LogWord(Log* log, Word self, Word number, char** words, const UniChar* scores, Word count, const Told* told, const WholeWord* ours, long n)
{
	const Word start = log->fAt;
	if (start - log->fTaken > kLogSize - kMostRecord) return;		// (the script does not keep up)
	if (count > kMost) count = kMost;
	Put(log, kRecord); Put(log, 0); Put(log, number); Put(log, 0); Put(log, told->fWhat); Put(log, told->fStrokes); Put(log, count); Put(log, (Word) n); Put(log, 0);
	PutText(log, told->fChosen);
	for (Word i = 0; i < count; i++) { Put(log, scores[i]); PutText(log, words[i]); }
	for (long i = 0; i < n; i++) { Put(log, (Word) ours[i].fScore); PutText(log, ours[i].fText); }
	Word strokes = At((Word) &told->fStrokes) & 0xffff, points = 0;		// (At: else it is read as a halfword)
	const Word group = Group(self, &strokes);
	for (Word i = 0; group != 0 && i < strokes; i++)
	{
		const Word stroke = Rom<Word>(kGetSub, self, group, i);
		const long size = Ram(stroke) ? Rom<long>(kStrokeSize, self, stroke) : 0;
		for (long j = 0; j < size && points < kMostPoints; j++, points++)
		{
			const Word at = Rom<Word>(kGetSamplePtAddress, self, stroke, (Word) j);
			const Word x = (Word) (Rom<int32_t>(kSampleX, self, at) >> 13), y = (Word) (Rom<int32_t>(kSampleY, self, at) >> 13);
			Put(log, (j == 0 ? 0x80000000 : 0) | (x & 0x7fff) << 16 | (y & 0xffff));
		}
	}
	log->fWord[(start + 8) & (kLogSize - 1)] = points;
	log->fWord[(start + 1) & (kLogSize - 1)] = log->fAt - start;
}

static void
EndLog(Join* j)
{
	Log* log = j->fLog;
	if (log == nullptr) return;
	j->fLog = nullptr;
	for (Word i = 0; i < kLogSize; i++) *(volatile Word*) &log->fWord[i] = 0;	// (it may hold a password)
	Rom<void>(kDisposPtr, (void*) log);
}

#ifdef LETTERS
static void
DropLetters(Join* j)
{
	const Byte* bytes = j->fLetters.fBytes;
	j->fLetters = { nullptr, 0 };
	if (bytes != nullptr) Rom<void>(kDisposPtr, (void*) bytes);
}
#endif

// `chosen` into `list`, `second` (if any), then Rosetta's others ==> how many
static Word
InOrder(const char* chosen, const char* second, char** words, const UniChar* scores, Word count, const char** list, UniChar* with)
{
	Word m = 0;
	list[m] = chosen; with[m++] = scores[0];
	if (second != nullptr && !Equal(second, chosen)) list[m] = second, with[m++] = scores[0];
	const Word first = m;
	for (Word i = 0; i < count && m < kMost; i++)
	{
		bool said = false;
		for (Word j = 0; j < first; j++) said = said || Equal(list[j], words[i]);
		if (!said) list[m] = words[i], with[m++] = scores[i];
	}
	return m;
}

// ==> how many guesses are in `list`, the better first; 0: as they are. `ours` has one more place, for words cut
static Word
Better(Join* join, Word self, char** words, UniChar* scores, Word strokes, Word count, bool inside, Told* told, WholeWord* ours, long* read, const char** list, UniChar* with, Comparing* c)
{
	bool letters = false;
	for (const char* p = words[0]; *p != 0; p++) letters = letters || IsLetter(*p) || (Byte) *p >= 128;
	const bool ink = scores[0] >= kInkScore, after = ink || !letters;
	WholeWord& cut = ours[kOurs];
	const auto change = [&](const char* to) -> Word {
		if (to == nullptr || Equal(to, words[0])) return 0;
		Tell(told->fChosen, to);
		told->fWhat = kChanged;
		return InOrder(to, nullptr, words, scores, count, list, with); };
	const char* number = ink ? nullptr : Number(&join->fWords, words, scores, (long) count, cut.fText);
	const bool sure = number != nullptr || (!after && Sure(&join->fWords, words, scores, (long) count));
	if (sure && number == nullptr) number = Degrees(words, scores, (long) count);
	if (sure && !IsDigitAndDegree(words[0]))
	{
		told->fWhat = kSure;
		return change(number);
	}
	const Word start = Rom<Word>(kTicks);
	if (!sure) cut.fText[0] = 0;
	Heights heights = { 0, 0 };
	const long n = *read = ReadStrokes(join, self, strokes, words[0], ours, sure ? nullptr : &cut, &heights, &told->fWhat, sure || after ? nullptr : c);
	TakeList(join);			// (the room for comparing letters came after the last reading)
	const Word then = Rom<Word>(kTicks);
	told->fStrokes += (then - start) << 16;
	if (sure)		// (but "9\xa1" may be "go")
	{
		told->fWhat = kSure;
		return change(n > 0 && IsWordForDegree(&join->fWords, words, scores, (long) count, ours) ? ours[0].fText : number);
	}
	if (n < 1)
		return 0;
	if (cut.fText[0] != 0)
	{
		Tell(told->fOurs, cut.fText); Tell(told->fChosen, cut.fText);
		told->fWhat = kCut;
		Word m = 0;
		list[m] = cut.fText; with[m++] = ink ? kInkWordScore : scores[0];
		for (Word i = 0; i < count && m < kMost; i++) list[m] = words[i], with[m++] = scores[i];
		return m;
	}
	Settle(ours, n);
	MIsTh(words[0], ours, n);
	const auto asWritten = [&](const char* chosen) { return inside ? SmallInside(&join->fWords, chosen, [&](long i) { return ours[i].fText; }, n, heights, cut.fText, ours) : chosen; };
	if (after)
	{
		Tell(told->fOurs, ours[0].fText);
		told->fWhat = kLeft;
		if (!IsWordAfterAll(ours, n, scores[0], kShortInkChance) && !IsDecadeAfterAll(words[0], ours, n) && !IsIAfterAll(words[0], ours, n)) return 0;
		const char* chosen = asWritten(ours[0].fText);
		Tell(told->fChosen, chosen);
		told->fWhat = kRescued;
		Word m = 0;
		for (long i = 0; i < n; i++) list[m] = i == 0 ? chosen : ours[i].fText, with[m++] = ink ? kInkWordScore : scores[0];
		for (Word i = 0; !ink && i < count && m < kMost; i++) list[m] = words[i], with[m++] = scores[i];
		return m;
	}
	const char* chosen = KeepRosettas(words, scores, (long) count, ours);
	if (chosen == nullptr) chosen = Choose(&join->fWords, words, scores, (long) count, ours, n, [&]([[maybe_unused]] const char* text, [[maybe_unused]] int32_t most) {
#ifdef LETTERS
		if (c->fMoves != nullptr && Rom<Word>(kTicks) - then <= kMostTicks) return FarFrom(c, text, most);
#endif
		return -1; });
	told->fStrokes += (Rom<Word>(kTicks) - then) << 16;
	if (Decade(chosen, cut.fText)) chosen = cut.fText;		// ("SOs" is no word)
	chosen = asWritten(chosen);
	Tell(told->fOurs, ours[0].fText); Tell(told->fChosen, chosen);
	told->fWhat = Equal(chosen, words[0]) ? kAgreed : kChanged;
	return InOrder(chosen, ours[0].fText, words, scores, count, list, with);
}

HIDDEN void
Hook(char** words, UniChar* scores, Word strokes, Word count)
{
	typedef void (*CheckWords)(char**, UniChar*, Word, Word);
	const CheckWords on = (CheckWords) kRosCheckWords;
	Join* join = There();
	const Word self = At(kRosRecognizer), engine = At(kCallBack + 4);
	// a drawing being grouped (+0x1c) and a field for no words: as they are
	if (join == nullptr || *(const Byte*) (self + 0x1c) != 0 || !Ram(engine) || count < 1 || count > 100
	 || (At(engine + kEngineArea) & kAreaWords) == 0 || (At(engine + kEngineArea) & kAreaNoWords) != 0)
		return on(words, scores, strokes, count);
	const Word root = At(kRootView), view = Ram(root) ? At(root + kCaretView) : 0;
	if (WritingPassword(view)) return on(words, scores, strokes, count);
#ifdef TRIAL
	Told* told = &join->fTold[join->fCalls % kSeen];
#else
	Told here, *told = &here;
#endif
	join->fCalls++;
	Tell(told->fRosetta, words[0]); Tell(told->fChosen, words[0]); told->fOurs[0] = 0;
	told->fStrokes = strokes; told->fWhat = kLeft;
	WholeWord ours[kOurs + 1]; const char* list[kMost]; UniChar with[kMost]; long n = 0; Comparing c; c.fMoves = nullptr;
	const Word where = Ram(view) ? At(view + kViewId) : 0, parent = Ram(view) ? At(view + kViewParent) : 0;
	const bool inside = join->fInside != 0 && (join->fInside == where || (Ram(parent) && join->fInside == At(parent + kViewId)));	// (a note's first word makes a paragraph in it)
	BeginList(join);
	const Word m = Better(join, self, words, scores, strokes, count, inside, told, ours, &n, list, with, &c);
	EndList(join);
	if (c.fMoves != nullptr)
	{
		const Word heap = Rom<Word>(kGetHeap);
		Rom<void>(kSetHeap, join->fHeap); Rom<void>(kDisposPtr, (void*) c.fMoves); Rom<void>(kSetHeap, heap);
	}
	if (join->fLog != nullptr) LogWord(join->fLog, self, join->fCalls, words, scores, count, told, ours, n);
	join->fInside = (m == 0 && scores[0] >= kInkScore) || EndsSentence(told->fChosen) ? 0 : where;		// (ink says nothing)
	if (m == 0) on(words, scores, strokes, count);
	else on((char**) list, with, strokes, m);
}

#include "selftest.inc"

// The made-up word read as a written one is, but from made-up lists: the ROM's (checked by their sum) are not walked ==> 1, or Install's refusal
static long
SelfTest(Join* join)
{
	WholePoint* points = Rom<WholePoint*>(kNewPtr, (Word) (kTestPoints * sizeof(WholePoint)));
	if (points == nullptr) return -8;
	long counts[kTestStrokes];
	const long strokes = TestInk(points, counts);
	const SmallWords rom = join->fWords;
	TestWords(&join->fWords);
	WholeWord ours[kTestGuesses];
	long most = kMostCurves;
	Word what;
	const long n = ReadPoints(join, points, counts, strokes, ours, kTestGuesses, &most, &what);
	join->fWords = rom;
	const long result = what == kNoRoom ? -8 : TestSum(ours, n) == TEST_SUM ? 1 : -7;
	Rom<void>(kDisposPtr, points);
	return result;
}


/*---- for the package's script ----*/

extern "C" Ref
Install(RefArg, RefArg network)
{
	if (There() != nullptr) return MakeInt(2);
	const Word object = At(kRosRecognizer);
	if (!Ram(object) || !Ram(At(object + 4)) || At(At(object + 4) + 8) != kRosTable) return MakeInt(-1);
	Join* j = Rom<Join*>(kNewPtr, (Word) sizeof(Join));
	if (j == nullptr) return MakeInt(-2);
	for (Word i = 0; i < sizeof(Join) / 4; i++) ((Word*) j)[i] = i < 5 ? At(object + 4 * i) : 0;
	j->fRosetta = (Word*) At(object + 4); j->fSelf = j; j->fTable = PassTable; j->fMark = kMark; j->fHeap = Rom<Word>(kGetHeap);
	// (a RefArg is the address of what holds it; locked: they are used where they lie, in the package)
	const Byte* n = Rom<const Byte*>(kLockedBinaryPtr, &network);
	const Byte* rom = nullptr;
	__asm__("" : "+r"(rom));			// (the ROM begins at 0, which the compiler would take for no address)
	int32_t why = 1;
	if (!OpenWhole(&j->fNetwork, n, (size_t) Rom<long>(kLength, network->ref))) why = -3;
	else if (!OpenSmallWords(&j->fWords, rom)) why = -4;
	else if ((why = (int32_t) SelfTest(j)) == 1 && !HandOver(kRosCheckWords, (Word) Hook)) why = -5;
	if (why == 1) { *(Word*) (object + 4) = (Word) j; return MakeInt(1); }
	Rom<void>(kUnlockRefArg, &network); Rom<void>(kDisposPtr, (void*) j);
	return MakeInt(why);
}

extern "C" Ref
Remove(RefArg, RefArg network)
{
	Join* j = There();
	if (j == nullptr) return MakeInt(0);
	if (!HandOver((Word) Hook, kRosCheckWords)) return MakeInt(-5);
	*(Word*) (At(kRosRecognizer) + 4) = (Word) j->fRosetta;
	j->fMark = 0;
	EndLog(j);
#ifdef LETTERS
	DropLetters(j);
#endif
	Rom<void>(kUnlockRefArg, &network); Rom<void>(kDisposPtr, (void*) j);
	return MakeInt(1);
}

#ifdef USER_WORDS
// Whether the user's words count, from the next word on
extern "C" Ref
UseWords(RefArg, RefArg on)
{
	Join* j = There();
	if (j == nullptr) return MakeInt(-10);
	j->fUseList = on->ref != kNil;
	return MakeInt(1);
}
#endif

#ifdef LETTERS
// The writer's own letters from now on, as they are kept (letters.inc); none if `letters` is empty ==> the bytes they take ready to compare, or a refusal
extern "C" Ref
UseLetters(RefArg, RefArg letters)
{
	Join* j = There();
	if (j == nullptr) return MakeInt(-10);
	DropLetters(j);
	const long size = Rom<long>(kLength, letters->ref);
	if (size < 1) return MakeInt(0);
	Byte* bytes = Rom<Byte*>(kNewPtr, (Word) size);
	WholePoint* points = Rom<WholePoint*>(kNewPtr, (Word) (kLetterPoints * sizeof(WholePoint)));
	if (bytes != nullptr && points != nullptr) j->fLetters = { bytes, MakeLetters(Rom<const Byte*>(kBinaryData, letters->ref), size, bytes, points) };
	else if (bytes != nullptr) Rom<void>(kDisposPtr, (void*) bytes);
	if (points != nullptr) Rom<void>(kDisposPtr, (void*) points);
	return MakeInt(j->fLetters.fBytes != nullptr ? (int32_t) j->fLetters.fSize : -2);
}

// The stroke of a script's `unit` added to `letter`, which has kLetterRoom; its box on the screen ==> the letter's size now, or 0
extern "C" Ref
Stroke(RefArg, RefArg unit, RefArg left, RefArg top, RefArg side, RefArg letter)
{
	const Word self = At(kRosRecognizer), stroke = At(((Word (*)(RefArg)) kStrokeFromRef)(unit) + 4);
	const int32_t x = (left->ref >> 2) * 8, y = (top->ref >> 2) * 8, wide = side->ref >> 2;
	if (!Ram(stroke) || wide < 1 || Rom<long>(kLength, letter->ref) != kLetterRoom) return MakeInt(0);
	return MakeInt((int32_t) AddStroke(Rom<Byte*>(kBinaryData, letter->ref), Rom<long>(kStrokeSizeOf, self, stroke), [&](long i) {
		const Word at = Rom<Word>(kGetSampleOf, self, stroke, (Word) i);
		return WholePoint{ ((Rom<int32_t>(kSampleX, self, at) >> 13) - x) * (kBoxSide / 8) / wide + kBoxEdge,
			((Rom<int32_t>(kSampleY, self, at) >> 13) - y) * (kBoxSide / 8) / wide + kBoxEdge }; }));
}
#endif

extern "C" Ref
LogWords(RefArg, RefArg how, RefArg out)
{
	Join* j = There();
	if (j == nullptr) return MakeInt(-10);
	const int32_t what = how->ref >> 2;
	if (what == 0) EndLog(j);
	if (what == 1 && j->fLog == nullptr)
	{
		Log* log = Rom<Log*>(kNewPtr, (Word) sizeof(Log));
		if (log == nullptr) return MakeInt(-2);
		log->fAt = log->fTaken = 0;
		j->fLog = log;
	}
	Log* log = j->fLog;
	if (what >= 2 && log != nullptr)
	{
		if (log->fTaken == log->fAt) return MakeInt(0);
		const Word length = log->fWord[(log->fTaken + 1) & (kLogSize - 1)];
		if (what == 2 || Rom<long>(kLength, out->ref) < (long) length * 4) return MakeInt((int32_t) length * 4);
		Word* to = Rom<Word*>(kBinaryData, out->ref);
		for (Word i = 0; i < length; i++)
		{
			volatile Word* from = &log->fWord[log->fTaken++ & (kLogSize - 1)];
			to[i] = *from; *from = 0;
		}
	}
	return MakeInt(log != nullptr);
}

#ifdef TRIAL
extern "C" Ref
Seen(RefArg, RefArg n, RefArg out)
{
	const Join* j = There();
	if (j == nullptr) return MakeInt(-10);
	const Word i = (Word) n->ref >> 2;
	if (i < j->fCalls && Rom<long>(kLength, out->ref) >= (long) sizeof(Told))
	{
		Byte* to = Rom<Byte*>(kBinaryData, out->ref); const Byte* from = (const Byte*) &j->fTold[i % kSeen];
		for (Word k = 0; k < sizeof(Told); k++) to[k] = from[k];
	}
	return MakeInt((int32_t) j->fCalls);
}
#endif
