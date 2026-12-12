r"""Compares two result files of tests\GameMath.cpp (the math of SR_GameServer, two compilers).

    python -I tools\compare_math.py <reference> <other> [--show N] [--allow N]

A line is "<kind> <integers> [f <floats as their bits>]". The integers (damage, prices, regions,
truncated positions: what players and the database see) have to be equal; the floats are reported
with the largest difference in units in the last place. The exit code is 1 when more than --allow
lines (default 0) differ in an integer.
"""
import argparse
import collections
import itertools


def ulps(a, b):
    def key(text):
        n = int(text, 16)
        return n if n < 0x80000000 else 0x80000000 - n
    return abs(key(a) - key(b))


def main():
    p = argparse.ArgumentParser()
    p.add_argument('reference')
    p.add_argument('other')
    p.add_argument('--show', type=int, default=5)
    p.add_argument('--allow', type=int, default=0)
    args = p.parse_args()
    lines, bad_int, bad_float = (collections.Counter() for _ in range(3))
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
                bad_int[kind] += 1
                if shown[kind] < args.show:
                    shown[kind] += 1
                    print('  %s\n  %s' % (a.strip(), b.strip()))
            if floats_a.strip() != floats_b.strip():
                bad_float[kind] += 1
                for x, y in zip(floats_a.split(), floats_b.split()):
                    worst[kind] = max(worst[kind], ulps(x, y))
    for kind, n in lines.items():
        print('%-8s %8d lines, %6d with another integer, %6d with another float (at most %d units)'
              % (kind, n, bad_int[kind], bad_float[kind], worst[kind]))
    raise SystemExit(1 if sum(bad_int.values()) > args.allow else 0)


main()
