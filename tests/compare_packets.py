"""Compares the packets two farms sent to the same test client.

  python tests/compare_packets.py <vc80 log> <x64 log>

The logs are what world_client.py --log and world_play.py --log write (run_servers.py --play
--log <folder> puts the second one into <folder>/play_packets.txt). Every opcode is compared:

  equal       the same packets on both sides
  same sizes  the packets differ in bytes; the positions are listed (object IDs, keys, random
              numbers and positions differ in every run, also between two runs of one build)
  OTHER SIZE  the opcode has one fixed size in the first log and another one in the second

Opcodes whose size depends on the content (a monster, a character) can have sizes that only one log
has seen; they are listed as "same sizes +". Exit code 1 when there is an OTHER SIZE.
"""
import sys


def load(path):
    packets = {}
    for line in open(path):
        part = line.split()
        if len(part) >= 4 and part[1] == '<':
            data = bytes.fromhex(part[4]) if len(part) > 4 else b''
            packets.setdefault((part[0], part[2]), []).append(data)
    return packets


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    a, b = load(sys.argv[1]), load(sys.argv[2])
    equal = other = 0
    for key in sorted(set(a) & set(b)):
        x, y = a[key], b[key]
        if set(x) == set(y):
            equal += 1
            continue
        sizes, sizes2 = set(map(len, x)), set(map(len, y))
        if len(sizes) == 1 and len(x) > 1 and sizes != sizes2:
            other += 1
            print('OTHER SIZE  %s %s: %s, %s' % (*key, sorted(sizes), sorted(sizes2)))
            continue
        at = sorted({i for p, q in zip(x, y) if len(p) == len(q)
                     for i in range(len(p)) if p[i] != q[i]})
        print('same sizes%s %s %s: %d and %d packets, bytes %s%s' % (
            '' if sizes == sizes2 else ' +', *key, len(x), len(y),
            ' '.join(map(str, at[:20])), ' ...' if len(at) > 20 else ''))
    for name, keys in (('first', set(a) - set(b)), ('second', set(b) - set(a))):
        for key in sorted(keys):
            print('only in the %s log: %s %s' % (name, *key))
    print('%d opcodes in both logs, %d equal, %d with another size' % (
        len(set(a) & set(b)), equal, other))
    return 1 if other else 0


if __name__ == '__main__':
    sys.exit(main())
