#!/usr/bin/env python3
"""The words the package Ink Reader has logged, out of a Newton's store or a note.

Purpose
    With "Log handwriting" on, the package puts each word's guesses and strokes
    into a soup of its own (LogWord in package/join.cpp).  This finds them in
    the store's bytes, without reading the store as such.  "Send words..."
    copies some of them into a note as text (Copy in package/app.ns.in).
Input
    Einstein's store, einstein.flash or internal.flash, or any other file with
    the words in it; or the text of one or more such notes, a mail's too.
Output
    A line a word, the oldest first: when it was written, which word it was
    since the package was switched on, what became of it, the word chosen, the
    time taken, Rosetta's guesses and the reader's, with their scores; from a
    note also what was meant, or that it stood beside such a word.  With
    -o FOLDER also each word's strokes, NNN.strokes in the lines' order, as
    readink and readsmall take them.
    A log holds all that was written, passwords too.  Words taken out of the
    soup may show for a while: a store erases late.
Invocation
    python3 tools/read_log.py einstein.flash|note.txt [-o FOLDER]
"""
import argparse, datetime, html, re, struct, sys
from pathlib import Path

WORD, MOST = b'WORD', 3400
NOTE = b'ink-reader-words 1'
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


def moves(text):
    """The points of a line of a stroke: differences, x then y, each 2d or -2d-1 as one, two or three figures of base 64."""
    out, at = [], 0
    while at < len(text):
        n = {'!': 2, '"': 3}.get(text[at], 0)
        z = 0
        for c in text[at + 1:at + 1 + n] if n else text[at]:
            if not 0 <= ord(c) - 63 < 64:
                raise ValueError
            z = z * 64 + ord(c) - 63
        if at + 1 + n > len(text):
            raise ValueError
        out.append(-(z + 1) // 2 if z & 1 else z // 2)
        at += n + 1
    if len(out) % 2:
        raise ValueError
    return list(zip(out[::2], out[1::2]))


def noted(text):
    """The text of notes ==> their words, each a record with what was meant ('' beside such a word) after it, and how many were damaged."""
    found, damaged = [], 0
    for note in text.split(NOTE.decode())[1:]:
        lines = [re.sub(r'^(?:> ?)+', '', l) for l in re.split(r'\r\n|\r|\n', note)]
        blocks = []
        for l in lines:
            if l.rstrip() == 'end':
                break
            if l[:2].rstrip() == 'w':
                blocks.append([])
            if blocks:
                blocks[-1].append(l)
        for block in blocks:
            head, meant, guesses, points, x, y = (), '', {'r': [], 'i': []}, [], 0, 0
            try:
                for l in block[1:]:
                    kind, rest = l[:1], l[2:]
                    if kind == 'm':
                        meant = html.unescape(rest)
                    elif kind == 'n':
                        head = [int(v) for v in rest.split()]
                    elif kind in guesses:
                        score, word = rest.split(' ', 1)
                        guesses[kind].append((html.unescape(word), int(score)))
                    elif kind in ('s', '+'):
                        if kind == 's':
                            x, y, rest = (rest + ' ').split(' ', 2)
                            x, y = int(x), int(y)
                            points.append(0x80000000 | (x & 0x7fff) << 16 | y & 0xffff)
                        for dx, dy in moves(rest.strip()):
                            x, y = x + dx, y + dy
                            points.append((x & 0x7fff) << 16 | y & 0xffff)
                number, when, what, count, ticks = head
                if not 0 <= what < len(WHAT) or not points:
                    raise ValueError
                found.append((when, number, what, count, ticks, html.unescape(block[0][2:]), guesses['r'], guesses['i'], tuple(points), meant))
            except ValueError:
                damaged += 1
    return found, damaged


def read(data):
    """==> the words of a store or of a note's text, what was meant (None: not known) after each; and how many were damaged."""
    found = [r + (None,) for r in records(data)]
    return noted(data.decode('utf-8', 'replace')) if NOTE in data and not found else (found, 0)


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
        found, damaged = read(a.store.read_bytes())
        if a.output:
            a.output.mkdir(parents=True, exist_ok=True)
        for i, (when, number, what, count, ticks, chosen, theirs, ours, points, meant) in enumerate(found):
            print('%03d %s %3d %-8s %-12s %2d strokes %4d points %5.2f s  Rosetta %s  Ink %s%s' % (
                i, (datetime.datetime(1904, 1, 1) + datetime.timedelta(minutes=when)).strftime('%Y-%m-%d %H:%M'), number,
                WHAT[what], chosen, count, len(points), ticks / 60,
                ' '.join('%s/%d' % g for g in theirs), ' '.join('%s/%.2f' % (t, s / 65536) for t, s in ours) or '-',
                '' if meant is None else '  Meant ' + meant if meant else '  Beside'))
            if a.output:
                (a.output / ('%03d.strokes' % i)).write_text(strokes(points), encoding='ascii')
    except OSError as e:
        sys.exit('read_log.py: %s' % e)
    print('%d words' % len(found) + (', %d more damaged' % damaged if damaged else ''))


if __name__ == '__main__':
    main()
