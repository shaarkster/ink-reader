// Rosetta + Ink in a package: Apple's Rosetta reads a word, the small ink reader (../../ternary/small.cpp) reads the same strokes, and the
// likelier word goes first; everything else is Rosetta's as before. For Newtons whose ROM is the US 2.1 (717006): checked, or nothing is done.
//
// How: Rosetta hands each word's guesses over through one pointer (gRosCallBack, and the copy the engine took of it when it woke). Hook() goes
// in there: guesses in, guesses with ours before them out, to the ROM's RosRecCheckWords. What it needs to remember is in a Join, found from
// anywhere because it stands in front of Rosetta's object (whose +4, TProtocol::Become's, leads to it; PassTable sends every call on). No code
// is put in RAM: the StrongARM's caches would not notice.
//   Install(network, words) ==> 1, 2 (was in place) or a refusal, under 0; Remove() ==> 1, 0 (was not) or a refusal
//   Seen(n, text) ==> how many words so far; in the 128 bytes of `text` the nth's "Rosetta's<0>", at 40 ours, at 80 the one chosen, at 120 what
//   became of it (kLeft...) and the strokes with, from bit 16, the sixtieths it took, 32 bits each
// What cannot be read (no memory, too long, not a field for words, ink) is left as Rosetta has it.
#include "../small/SmallReader.h"
typedef uint32_t Word; typedef int32_t Ref; typedef uint8_t Byte; typedef uint16_t UniChar;
struct RefHandle { Ref ref; Word stackPos; }; typedef RefHandle* const& RefArg;
#define HIDDEN extern "C" __attribute__((visibility("hidden")))

// The ROM's: these by their addresses in the US 2.1 ...
enum : Word { kCallBack = 0x0c10195c, kRosRecognizer = 0x0c10194c, kRosCheckWords = 0x01b77bb4, kRosTable = 0x00388d44,
	kEngineCallBack = 0x1c8, kEngineArea = 0x1f4 };			// (in the engine's own block, whose address is the word after gRosCallBack)
// ... and these by their places in the public jump table, the same in every 2.x
enum : Word { kBinaryData = 0x828, kLength = 0x978, kDisposPtr = 0x1780, kGetHeap = 0x17b8, kSetHeap = 0x184c, kNewPtr = 0x180c, kLockedBinaryPtr = 0x29bc,
	kUnlockRefArg = 0x2b54, kGetPartialGroup = 0x2d10, kGetSamplePtAddress = 0x2d14, kGetSub = 0x2d34, kSampleX = 0x2d60, kSampleY = 0x2d64,
	kStrokeSize = 0x2d68, kSubCount = 0x2d74, kTicks = 0x1fec };
template<class R, class... A> static inline R Rom(Word place, A... a) { return ((R (*)(A...)) (0x01800000 + place))(a...); }
static inline Ref MakeInt(int32_t v) { return (Ref) ((Word) v << 2); }

enum { kMark = 0x4a4f494e, kSeen = 8, kMostStrokes = 40, kMostPoints = 3000, kMostMoves = 400, kMost = 10 };
enum { kNotDone, kLeft, kAgreed, kChanged, kNoRoom, kNotRead, kSure };	// what became of a word
enum : Word { kAreaWords = 0x4e0, kAreaNoWords = 0x1001 };		// (RosRecognizer.cpp's AreaTakesWords)

struct Told { char fRosetta[40], fOurs[40], fChosen[40]; Word fWhat, fStrokes; };	// (fStrokes: from bit 16 on, the time we took, in sixtieths)
struct Join
{
	Word		fFirst;			// Rosetta's object's first five, but ...
	Join*		fSelf;
	const Word*	fTable;			// ... PassTable
	Word		fMonitor, fDomain;
	Word*		fRosetta;		// +0x14  where PassTable sends the calls
	Word		fMark, fHeap, fCalls;
	WholeNetwork fNetwork;
	SmallWords	fWords;
	Told		fTold[kSeen];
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
#include "runtime.inc"


/*---- reading ----*/

static long
ReadStrokes(Join* join, Word self, Word strokes, WholeWord* ours, Word* what)
{
	*what = kNotRead;
	Byte found = 0;
	Word group = Rom<Word>(kGetPartialGroup, self, &found);
	if (found == 0) group = At(self + 0x14);			// a word read again
	if (!Ram(group)) return 0;
	const Word subs = Rom<Word>(kSubCount, self, group);
	if (strokes > subs) strokes = subs;
	if (strokes < 1 || strokes > kMostStrokes) return 0;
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
	int32_t* moves = nullptr; void* memory = nullptr; long n = 0;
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
		const long frames = WholeMoves(points, counts, (long) strokes, nullptr, kMostMoves);
		if (frames < 1) *what = kNotRead;
		else if ((moves = Rom<int32_t*>(kNewPtr, (Word) frames * 12)) != nullptr
			  && (memory = Rom<void*>(kNewPtr, (Word) SmallRoom(&join->fNetwork, frames))) != nullptr)
		{
			WholeMoves(points, counts, (long) strokes, moves, frames);
			*what = kNotRead;
			n = ReadSmall(&join->fNetwork, &join->fWords, moves, frames, memory, ours, kOurs);
		}
	}
	if (memory != nullptr) Rom<void>(kDisposPtr, memory);
	if (moves != nullptr) Rom<void>(kDisposPtr, moves);
	if (points != nullptr) Rom<void>(kDisposPtr, points);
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

HIDDEN void
Hook(char** words, UniChar* scores, Word strokes, Word count)
{
	typedef void (*CheckWords)(char**, UniChar*, Word, Word);
	const CheckWords on = (CheckWords) kRosCheckWords;
	Join* join = There();
	const Word self = At(kRosRecognizer), engine = At(kCallBack + 4);
	// a drawing being grouped (+0x1c), a field for no words, and what Rosetta leaves as ink: as they are
	if (join == nullptr || *(const Byte*) (self + 0x1c) != 0 || !Ram(engine) || count < 1 || count > 100
	 || (At(engine + kEngineArea) & kAreaWords) == 0 || (At(engine + kEngineArea) & kAreaNoWords) != 0)
		return on(words, scores, strokes, count);
	Told* told = &join->fTold[join->fCalls++ % kSeen];
	Tell(told->fRosetta, words[0]); Tell(told->fChosen, words[0]); told->fOurs[0] = 0;
	told->fStrokes = strokes; told->fWhat = kLeft;
	bool letters = false;
	for (const char* p = words[0]; *p != 0; p++) letters = letters || IsLetter(*p) || (Byte) *p >= 128;
	if (!letters || scores[0] >= kInkScore)
		return on(words, scores, strokes, count);

	if (Sure(&join->fWords, words, scores, (long) count))
	{
		told->fWhat = kSure;
		return on(words, scores, strokes, count);
	}
	WholeWord ours[kOurs];
	const Word start = Rom<Word>(kTicks);
	const long n = ReadStrokes(join, self, strokes, ours, &told->fWhat);
	told->fStrokes += (Rom<Word>(kTicks) - start) << 16;
	if (n < 1)
		return on(words, scores, strokes, count);
	const char* chosen = Choose(&join->fWords, words, scores, (long) count, ours, n);
	Tell(told->fOurs, ours[0].fText); Tell(told->fChosen, chosen);
	told->fWhat = Equal(chosen, words[0]) ? kAgreed : kChanged;
	// the chosen one, our best, then Rosetta's
	const char* list[kMost]; UniChar with[kMost]; Word m = 0;
	list[m] = chosen; with[m++] = scores[0];
	if (!Equal(ours[0].fText, chosen)) list[m] = ours[0].fText, with[m++] = scores[0];
	const Word first = m;
	for (Word i = 0; i < count && m < kMost; i++)
	{
		bool said = false;
		for (Word j = 0; j < first; j++) said = said || Equal(list[j], words[i]);
		if (!said) list[m] = words[i], with[m++] = scores[i];
	}
	on((char**) list, with, strokes, m);
}


/*---- for the package's script ----*/

extern "C" Ref
Install(RefArg, RefArg network, RefArg words)
{
	if (There() != nullptr) return MakeInt(2);
	const Word object = At(kRosRecognizer);
	if (!Ram(object) || !Ram(At(object + 4)) || At(At(object + 4) + 8) != kRosTable) return MakeInt(-1);
	Join* j = Rom<Join*>(kNewPtr, (Word) sizeof(Join));
	if (j == nullptr) return MakeInt(-2);
	for (Word i = 0; i < sizeof(Join) / 4; i++) ((Word*) j)[i] = i < 5 ? At(object + 4 * i) : 0;
	j->fRosetta = (Word*) At(object + 4); j->fSelf = j; j->fTable = PassTable; j->fMark = kMark; j->fHeap = Rom<Word>(kGetHeap);
	// (a RefArg is the address of what holds it; locked: they are used where they lie, in the package)
	const Byte* n = Rom<const Byte*>(kLockedBinaryPtr, &network); const Byte* w = Rom<const Byte*>(kLockedBinaryPtr, &words);
	int32_t why = 1;
	if (!OpenWhole(&j->fNetwork, n, (size_t) Rom<long>(kLength, network->ref))) why = -3;
	else if (!OpenSmallWords(&j->fWords, w, (size_t) Rom<long>(kLength, words->ref))) why = -4;
	else if (!HandOver(kRosCheckWords, (Word) Hook)) why = -5;
	if (why == 1) { *(Word*) (object + 4) = (Word) j; return MakeInt(1); }
	Rom<void>(kUnlockRefArg, &network); Rom<void>(kUnlockRefArg, &words); Rom<void>(kDisposPtr, (void*) j);
	return MakeInt(why);
}

extern "C" Ref
Remove(RefArg, RefArg network, RefArg words)
{
	Join* j = There();
	if (j == nullptr) return MakeInt(0);
	if (!HandOver((Word) Hook, kRosCheckWords)) return MakeInt(-5);
	*(Word*) (At(kRosRecognizer) + 4) = (Word) j->fRosetta;
	j->fMark = 0;
	Rom<void>(kUnlockRefArg, &network); Rom<void>(kUnlockRefArg, &words); Rom<void>(kDisposPtr, (void*) j);
	return MakeInt(1);
}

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
