r"""Compares the packet types of an x86 and an x64 build: the bytes to the client and between the
servers have to be the same in both.

    build.cmd WIRE_CHECK=1 servers gameserver
    build.cmd WIRE_CHECK=1 ARCH=x64 servers gameserver
    python tools\check_packets.py [build\wire\obj build\x64\wire\obj]

A WIRE_CHECK build leaves the symbol BSWireType<T, sizeof(T)>::Mark in an object for every type T
that the object writes into or reads from a message, a byte stream or a reference data row
(JMX_Library\BSLib\WireCheck.h). Per object, both builds must hold the same types with the same
sizes: a DWORD that became a DWORD_PTR is another type, a struct with a pointer has another size,
and a pointer itself is refused in both. Exit code 1 with a list when something differs.
"""

import os
import re
import struct
import sys

# ?Mark@?$BSWireType@<type and size>@@SAXXZ (static void __cdecl); x86 and x64 decorate it alike
# but for the pointers in T ("E": __ptr64).
MARK = re.compile(rb'\?Mark@\?\$BSWireType@(.+)@@SAXXZ$')
BIGOBJ = bytes.fromhex('c7a1bad1eebaa94baf20faf66aa4dcb8')


def symbols(data):
    """The names of the symbols of a COFF object (also a /bigobj one)."""
    if data[:4] == b'\x00\x00\xff\xff' and data[12:28] == BIGOBJ:
        table, count = struct.unpack_from('<II', data, 48)
        size = 20
    else:
        table, count = struct.unpack_from('<II', data, 8)
        size = 18
    if not table:
        return
    strings = table + count * size
    i = 0
    while i < count:
        at = table + i * size
        if data[at:at + 4] == b'\0\0\0\0':
            name = strings + struct.unpack_from('<I', data, at + 4)[0]
            yield data[name:data.index(b'\0', name)]
        i += 1 + data[at + size - 1]


def wire_types(path):
    """The decorated types (with their sizes) of an object."""
    with open(path, 'rb') as f:
        data = f.read()
    # A type local to a function carries the function's signature, which has pointers: cut it.
    return {re.sub(r'(@\?\w+@?\?\?.*?@@).*(?=\$0)', r'\1', m.group(1).decode('latin-1'))
            for m in map(MARK.match, symbols(data)) if m}


def objects(root):
    found = {}
    for folder, _, names in os.walk(root):
        for name in names:
            if name.lower().endswith('.obj'):
                path = os.path.join(folder, name)
                found[os.path.relpath(path, root)] = wire_types(path)
    return found


SIMPLE = {'C': 'signed char', 'D': 'char', 'E': 'BYTE', 'F': 'short', 'G': 'WORD', 'H': 'int',
          'I': 'UINT', 'J': 'long', 'K': 'DWORD', 'M': 'float', 'N': 'double',
          '_J': '__int64', '_K': 'unsigned __int64 (DWORD_PTR of x64)', '_N': 'bool',
          '_W': 'wchar_t'}


def number(code):
    """The decorated number at the end of a type ($0 ...)."""
    if re.match(r'^\d$', code):
        return int(code) + 1
    value = 0
    for c in code.rstrip('@'):
        value = value * 16 + ord(c) - 65
    return value


def readable(text):
    name, _, size = text.rpartition('$0')
    if name in SIMPLE:
        name = SIMPLE[name]
    elif re.match(r'^[UVT].*@@$', name):
        name = '::'.join(reversed([p for p in name[1:-2].split('@') if p]))
    elif re.match(r'^P', name):
        name = 'pointer ' + name
    return '%s, %d bytes' % (name, number(size))


def main():
    roots = sys.argv[1:] or ['build\\wire\\obj', 'build\\x64\\wire\\obj']
    if len(roots) != 2:
        sys.exit(__doc__)
    x86, x64 = objects(roots[0]), objects(roots[1])
    errors = []
    for name in sorted(set(x86) ^ set(x64)):
        errors.append('%s: only in %s' % (name, roots[0] if name in x86 else roots[1]))
    total, types = 0, set()
    for name in sorted(set(x86) & set(x64)):
        a, b = x86[name], x64[name]
        total += len(a)
        types |= a
        errors += ['%s: x86 only: %s' % (name, readable(t)) for t in sorted(a - b)]
        errors += ['%s: x64 only: %s' % (name, readable(t)) for t in sorted(b - a)]
        errors += ['%s: a pointer in a packet: %s' % (name, readable(t))
                   for t in sorted(a & b) if t.startswith('P')]
    if not total:
        errors.append('no packet types found: are these WIRE_CHECK=1 builds?')
    for e in errors:
        print(e)
    print('%d objects, %d uses, %d types, %d differences'
          % (len(set(x86) & set(x64)), total, len(types), len(errors)))
    return 1 if errors else 0


if __name__ == '__main__':
    sys.exit(main())
