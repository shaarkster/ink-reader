"""The small reader's word list: words alike in how they end share it. For small/SmallReader.cpp.

In: words.tsv, the full-size reader's (tools/full_words.py: "word<TAB>bonus" lines, "word" for none, "<TAB>count" last).
Out: 'NINW', version 1, how many words, how many entries, the 16 bonuses (65536 is 1; the first unused), then the entries,
32-bit big-endian: the letter (bits 25-31), whether it is the last of its place (24), the word's bonus if one ends here
(20-23: 1-15, 0 when none ends), where the letters after it start (0-19, 0 for none). Entry 0's letters are the first ones.
Checked: read back, it holds the same words and bonuses.
Invocation: python3 tools/small_words.py words.tsv small-words.bin"""
import struct, sys
def load(path):
    L = open(path, encoding='ascii').read().split('\n'); W = {}
    for l in L[:-2]: w, _, b = l.partition('\t'); W[w] = float(b or 0)
    assert L[-1] == '' and int(L[-2][1:]) == len(W); return W
def build(W):
    b = sorted(set(W.values())); assert len(b) <= 15; code = {w: 1 + b.index(v) for w, v in W.items()}; T = {}
    for w in W:
        n = T
        for c in w[:-1]: n = n.setdefault(c, [0, {}])[1]
        n.setdefault(w[-1], [0, {}])[0] = code[w]
    seen = {}; E = [0]		# a place (its letters in order) -> where it starts
    sys.setrecursionlimit(9999)
    def put(n):
        if not n: return 0
        k = tuple((c, n[c][0], put(n[c][1])) for c in sorted(n))
        if k not in seen:
            seen[k] = len(E)
            for i, (c, e, to) in enumerate(k): E.append(ord(c) << 25 | (i == len(k) - 1) << 24 | e << 20 | to)
        return seen[k]
    E[0] = 1 << 24 | put(T); assert len(E) < 1 << 20
    return E, [0] + [round(65536 * v) for v in b] + [0] * (15 - len(b))
def words(E):
    out = {}
    def go(at, w):
        while at:
            x = E[at]; v = w + chr(x >> 25)
            if x >> 20 & 15: out[v] = x >> 20 & 15
            go(x & 0xfffff, v)
            if x >> 24 & 1: break
            at += 1
    go(E[0] & 0xfffff, ''); return out
if __name__ == '__main__':
    W = load(sys.argv[1]); E, B = build(W); back = words(E)
    assert back.keys() == W.keys() and all(B[back[w]] == round(65536 * v) for w, v in W.items())
    open(sys.argv[2], 'wb').write(struct.pack('>4s3L16l', b'NINW', 1, len(W), len(E), *B) + struct.pack(f'>{len(E)}L', *E)); print(f'{len(W)} words, {len(E)} entries, {80 + 4 * len(E)} bytes')
