"""The curves as tables for SmallReader.cpp: 1 is 65536, steps of a sixteenth up to 12 (log: 64ths from 1 to 2). python3 tables.py > tables.inc"""
from math import exp, log, log1p
r = lambda n, f: '{ ' + ', '.join(str(round(65536 * f(i))) for i in range(n)) + ' };'
print('// made by tables.py')
print('static const uint16_t kSigmoidOverHalf[194] =', r(194, lambda i: 1 / (1 + exp(-i / 16)) - .5))
print('static const uint16_t kExp[194] =', r(194, lambda i: exp(-i / 16) if i else 0) + '		// (the first is 1, which does not fit: SmallReader.cpp has it)')
print('static const uint16_t kLogOnePlusExp[194] =', r(194, lambda i: log1p(exp(-i / 16))))
print('static const uint16_t kLog[66] =', r(66, lambda i: log(1 + i / 64)))
