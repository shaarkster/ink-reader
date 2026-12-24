#!/usr/bin/env python3
"""The words "Rosetta + Ink" has logged, out of a Newton's store.

Purpose
    With "Log handwriting" on, the package puts each word's guesses and strokes
    into a soup of its own (LogWord in package/join.cpp).  This finds them in
    the store's bytes, without reading the store as such.
Input
    Einstein's store, einstein.flash or internal.flash, or any other file with
    the words in it.
Output
    A line a word, the oldest first: when it was written, which word it was
    since the package was switched on, what became of it, the word chosen, the
    time taken, Rosetta's guesses and the reader's, with their scores.  With
    -o FOLDER also each word's strokes, NNN.strokes in the lines' order, as
    readink and readsmall take them.
    A log holds all that was written, passwords too.  Words taken out of the
    soup may show for a while: a store erases late.
Invocation
    python3 tools/read_log.py einstein.flash [-o FOLDER]
"""
import argparse, datetime, struct, sys
from pathlib import Path

WORD, MOST = b'WORD', 3400
WHAT = ('not done', 'left', 'agreed', 'changed', 'no room', 'not read', 'sure', 'rescued', 'cut')


def record(data):
    """A record's words ==> (when, number, what, strokes, ticks, chosen, Rosetta's guesses, ours, points), or None if it is none."""
    number, when, what, strokes, theirs, ours, points = data[2:9]
    place, end = 9, len(data) - points
    if what >= len(WHAT) or theirs > 10 or ours > 5 or end <= place:
        return None

    def text():
        nonlocal place
        b = b''
        while place < end and b'\0' not in b:
            b += struct.pack('>I', data[place])
            place += 1
        return b.split(b'\0')[0].decode('mac_roman')

    def guesses(count):
        nonlocal place
        out = []
        while len(out) < count and place < end:
            place += 1
            score = data[place - 1]
            out.append((text(), score - (score >> 31 << 32)))
        return out
    chosen, theirs, ours = text(), guesses(theirs), guesses(ours)
    return (when, number, what, strokes & 0xffff, strokes >> 16, chosen, theirs, ours, data[end:]) if place == end else None


def records(store):
    """==> the records in the store's bytes, each once, the oldest first."""
    found, at = {}, store.find(WORD)
    while at >= 0:
        length = int.from_bytes(store[at + 4:at + 8], 'big')
        if 10 <= length <= MOST and at + 4 * length <= len(store):
            whole = store[at:at + 4 * length]
            r = record(struct.unpack('>%dI' % length, whole))
            if r:
                found[whole] = r
        at = store.find(WORD, at + 1)
    return sorted(found.values(), key=lambda r: r[:2])


def strokes(points):
    """==> the lines of a .strokes file: x, y, a time (none is known: 10 ms a point) and 0 where a stroke begins."""
    signed = lambda v, bits: v - (1 << bits) if v >> (bits - 1) else v
    return ''.join('%s %s %d %d\n' % (signed(p >> 16 & 0x7fff, 15) / 8, signed(p & 0xffff, 16) / 8, 10 * i, not p >> 31) for i, p in enumerate(points))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('store', type=Path)
    ap.add_argument('-o', '--output', type=Path)
    a = ap.parse_args()
    try:
        found = records(a.store.read_bytes())
        if a.output:
            a.output.mkdir(parents=True, exist_ok=True)
        for i, (when, number, what, count, ticks, chosen, theirs, ours, points) in enumerate(found):
            print('%03d %s %3d %-8s %-12s %2d strokes %4d points %5.2f s  Rosetta %s  Ink %s' % (
                i, (datetime.datetime(1904, 1, 1) + datetime.timedelta(minutes=when)).strftime('%Y-%m-%d %H:%M'), number,
                WHAT[what], chosen, count, len(points), ticks / 60,
                ' '.join('%s/%d' % g for g in theirs), ' '.join('%s/%.2f' % (t, s / 65536) for t, s in ours) or '-'))
            if a.output:
                (a.output / ('%03d.strokes' % i)).write_text(strokes(points), encoding='ascii')
    except OSError as e:
        sys.exit('read_log.py: %s' % e)
    print('%d words' % len(found))


if __name__ == '__main__':
    main()
