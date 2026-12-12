r"""Checks that the programs of a NO_UI build load no DLL for windows, drawing or dialogs.

    python -I tools\check_imports.py <folder with the exes and DLLs>

Prints every file with its machine and its DLLs; exit code 1 when one of WINDOW_DLLS is among them
(delay-loaded ones too) or the folder has no program.
"""
import glob
import os
import struct
import sys

WINDOW_DLLS = {'user32.dll', 'gdi32.dll', 'shell32.dll', 'comctl32.dll', 'comdlg32.dll',
               'oleaut32.dll'}


def imports(path):
    """(machine, DLL names) of a PE32 or PE32+ file."""
    with open(path, 'rb') as f:
        d = f.read()
    pe = struct.unpack_from('<I', d, 0x3C)[0]
    machine, sections = struct.unpack_from('<HH', d, pe + 4)
    optional = pe + 24
    size = struct.unpack_from('<H', d, pe + 20)[0]
    wide = struct.unpack_from('<H', d, optional)[0] == 0x20B
    folders = optional + (112 if wide else 96)
    table = [struct.unpack_from('<4I', d, optional + size + 40 * i + 8) for i in range(sections)]

    def offset(rva):
        for virtual_size, at, raw_size, raw in table:
            if at <= rva < at + max(virtual_size, raw_size):
                return rva - at + raw
        raise ValueError('%s: address %X in no section' % (path, rva))

    def text(rva):
        at = offset(rva)
        return d[at:d.index(b'\0', at)].decode('ascii').lower()

    names = []
    for folder, entry, name_at in ((1, 20, 12), (13, 32, 4)):       # imports, delay imports
        rva = struct.unpack_from('<I', d, folders + 8 * folder)[0]
        at = offset(rva) if rva else 0
        while at and any(d[at:at + entry]):
            names.append(text(struct.unpack_from('<I', d, at + name_at)[0]))
            at += entry
    return {0x14C: 'x86', 0x8664: 'x64'}.get(machine, hex(machine)), names


def main():
    files = [p for p in sorted(glob.glob(os.path.join(sys.argv[1], '*')))
             if p.lower().endswith(('.exe', '.dll'))]
    bad = not files
    for path in files:
        machine, names = imports(path)
        found = WINDOW_DLLS.intersection(names)
        bad = bad or bool(found)
        print('%-6s %-24s %s%s' % (machine, os.path.basename(path), ' '.join(names),
                                   '   <- ' + ' '.join(sorted(found)) if found else ''))
    print('a window DLL is loaded' if bad else 'no window DLL')
    sys.exit(1 if bad else 0)


main()
