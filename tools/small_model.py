#!/usr/bin/env python3
"""Turn a trained network into the file small/SmallReader.cpp reads.

Purpose: as full_model.py, for the small reader: every weight between the
cells becomes -1, 0 or 1 times a number of its row's; the first layer's
inputs keep 8 bits. The network must have been trained so (with the same rule
as `three` below), on the curves WholeCurves makes (small/SmallReader.cpp), or
it reads badly.

Inputs: a model folder: model.pt (the state dict: lstm.*, out.*) and
alphabet.json (a list of characters).
Output: the file, big-endian; 65536 is 1 in the whole numbers:
    'NINK', version 6, letters, hidden, layers, inputs       (6 longs)
    the letters, a byte each (ASCII), each once, and zeros up to a multiple of 4
    for each layer, for each direction (forwards, backwards):
        the inputs' weights, then the hidden state's, five to a byte (-1, 0, 1
        as 0, 1, 2 in base 3, the first the lowest): for each group of five
        inputs a byte for each of the 4 x hidden gates (PyTorch's order:
        input, forget, cell, output); the first layer's inputs have a signed
        byte a weight, a column of the gates for each input;
        two rows of 4 x hidden numbers of 2 bytes, no sign: what the inputs'
        sum is times (in the first layer 65536 x 16 is 1), what the state's is
        times; a row of longs: the bias
    the linear layer's weights, signed bytes, a column (letters + 1) for each
    of 2 x hidden; what each letter's sum is times (65536 x 256 is 1); the
    biases; the blank is first
A trained network carries the terms of what it was trained on, and is not
in the repository.

Invocation (PyTorch and NumPy needed):
    python3 tools/small_model.py <model folder> -o small-model.bin
"""
import argparse, json, struct
from pathlib import Path

import numpy as np
import torch


def three(w):
    """The weights as -1, 0 and 1, and the number each row is times."""
    t = torch.sign(w) * (w.abs() > .7 * w.abs().mean(1, keepdim=True))
    return t.numpy().astype(int), ((w * t).sum(1) / t.abs().sum(1).clamp(min=1)).numpy()


def packed(t):
    t = np.pad(t, ((0, 0), (0, -t.shape[1] % 5))) + 1
    return (t.reshape(t.shape[0], -1, 5) @ [1, 3, 9, 27, 81]).T.astype(np.uint8).tobytes()


def eight(w):
    """The weights as signed bytes, a column after another, and the number each row is times."""
    times = np.maximum(abs(w).max(1), 1e-9) / 127
    return np.rint(w / times[:, None]).astype(np.int8).T.tobytes(), times


def longs(x, one=65536):
    return np.rint(np.asarray(x) * one).astype('>i4').tobytes()


def halves(x, one=65536):
    v = np.rint(np.asarray(x) * one)
    if v.min() < 0 or v.max() > 65535:
        raise SystemExit('small_model.py: a number does not fit two bytes')
    return v.astype('>u2').tobytes()


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('folder', type=Path)
    ap.add_argument('-o', '--output', required=True, type=Path)
    a = ap.parse_args()
    letters = json.loads((a.folder / 'alphabet.json').read_text())
    net = {k: v.double() for k, v in torch.load(a.folder / 'model.pt', map_location='cpu', weights_only=True).items()}
    layers = sum(k.startswith('lstm.weight_ih') for k in net) // 2
    hidden, inputs = net['lstm.weight_hh_l0'].shape[1], net['lstm.weight_ih_l0'].shape[1]
    out = struct.pack('>4s5L', b'NINK', 6, len(letters), hidden, layers, inputs) + ''.join(letters).encode('ascii')
    out += bytes(-len(letters) % 4)
    for layer in range(layers):
        for way in ('', '_reverse'):
            name = '_l%d%s' % (layer, way)
            weights = net['lstm.weight_ih' + name]
            if layer == 0:
                by_input, times = eight(weights.numpy())
                times = halves(times, 65536 * 16)
            else:
                by_input, times = three(weights)
                by_input, times = packed(by_input), halves(times)
            by_state, state_times = three(net['lstm.weight_hh' + name])
            out += by_input + packed(by_state) + times + halves(state_times)
            out += longs(net['lstm.bias_ih' + name] + net['lstm.bias_hh' + name])
    last, times = eight(net['out.weight'].numpy())
    out += last + longs(times, 65536 * 256) + longs(net['out.bias'])
    a.output.write_bytes(out)
    print('%d letters, %d layers of %d, %d bytes' % (len(letters), layers, hidden, len(out)))


if __name__ == '__main__':
    main()
