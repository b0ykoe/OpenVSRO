r"""Compares two result files of tests\GameMath.cpp (the math of SR_GameServer, two compilers).

    python -I tools\compare_math.py <reference> <other> [--show N] [--allow N] [--step N]

A line is "<kind> <integers> [f <floats as their bits>]". The integers (damage, prices, regions,
truncated positions: what players and the database see) have to be equal; the floats are reported
with the largest difference in units in the last place. The exit code is 1 when more than --allow
lines (default 0) differ in an integer by more than --step (default 0; 1 for an x64 build, whose
SSE2 math rounds a truncated value to the other side now and then).
"""
import argparse
import collections
import itertools


def ulps(a, b):
    def key(text):
        n = int(text, 16)
        return n if n < 0x80000000 else 0x80000000 - n
    return abs(key(a) - key(b))


def apart(a, b):
    """The largest difference between the integers of two lines (None: not the same fields)."""
    a, b = a.split(), b.split()
    if len(a) != len(b) or a[:1] != b[:1]:
        return None
    return max([abs(int(x) - int(y)) for x, y in zip(a[1:], b[1:])] or [0])


def main():
    p = argparse.ArgumentParser()
    p.add_argument('reference')
    p.add_argument('other')
    p.add_argument('--show', type=int, default=5)
    p.add_argument('--allow', type=int, default=0)
    p.add_argument('--step', type=int, default=0)
    args = p.parse_args()
    lines, bad_int, bad_float, steps = (collections.Counter() for _ in range(4))
    worst = collections.defaultdict(int)
    shown = collections.Counter()
    with open(args.reference) as fa, open(args.other) as fb:
        for a, b in itertools.zip_longest(fa, fb, fillvalue=''):
            kind = (a or b).split(' ', 1)[0].strip()
            lines[kind] += 1
            if a == b:
                continue
            ints_a, _, floats_a = a.partition(' f ')
            ints_b, _, floats_b = b.partition(' f ')
            if ints_a.strip() != ints_b.strip():
                n = apart(ints_a, ints_b)
                if n is not None and n <= args.step:
                    steps[kind] += 1
                else:
                    bad_int[kind] += 1
                if shown[kind] < args.show:
                    shown[kind] += 1
                    print('  %s\n  %s' % (a.strip(), b.strip()))
            if floats_a.strip() != floats_b.strip():
                bad_float[kind] += 1
                for x, y in zip(floats_a.split(), floats_b.split()):
                    worst[kind] = max(worst[kind], ulps(x, y))
    for kind, n in lines.items():
        print('%-8s %8d lines, %6d with another integer%s, %6d with another float (at most %d '
              'units)' % (kind, n, bad_int[kind], ', %6d within %d' % (steps[kind], args.step)
                          if args.step else '', bad_float[kind], worst[kind]))
    raise SystemExit(1 if sum(bad_int.values()) > args.allow else 0)


main()
