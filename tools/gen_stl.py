r"""Writes the checked C++ library headers of the v145 build: <OUT>\stl\{vector,deque,list,xstring,
xtree,
xhash}, copies of the installed MSVC library's headers with two changes. tools\gen_ninja.py runs
it; targets.py puts the folder in front of the include path.

Why: VC++ 2005 (_SECURE_SCL=1, _SECURE_SCL_THROWS=1) threw std::out_of_range from every failed
iterator or subscript check, and the servers rely on it: a message handler that indexes a vector
with a value from the network is inside a catch (...) that drops the message and keeps the server
up. The current library makes the same checks at _ITERATOR_DEBUG_LEVEL=1, but

1. the checked functions are noexcept, so a throw out of one ends in std::terminate wherever the
   compiler keeps that boundary (it depends on inlining). The unconditional noexcept is removed
   from the iterator operators and from the functions the library marks "strengthened" (the
   standard does not ask for noexcept there): operator[], front, back, pop_back, erase, ...
   Constructors, destructors, swap, data, size and the conditional noexcept(...) stay, so the
   containers still move their elements.
2. the list and map / set iterators (the hash containers' too) are only checked at level 2, which
   changes the container layouts. Their checks are switched on from level 1 on: dereferencing,
   incrementing or erasing end(), decrementing begin(), comparing iterators of two containers.
   VC++ 2005 checked the same.

What a failed check does is _MSVC_STL_DOOM_FUNCTION, BSLib\Toolset.h. Nothing of the library is in
the repository: the copies are made from the compiler that builds. A header that no longer has
the expected shape stops the build here; tests\StlChecks.cpp tests the result.
"""
import os
import re
import sys

HEADERS = ('vector', 'deque', 'list', 'xstring', 'xtree', 'xhash')
ITERATOR_CLASS = re.compile(r'^class _(Vector|Vb|Deque|String|List|Tree)_'
                            r'(unchecked_)?(const_)?iterator\b')
# The functions of an iterator class that check, or call one that does.
ITERATOR_FUNC = re.compile(r'\b(operator\W|_Verify_offset\(|_Verify_range\(|_Compat\(|'
                           r'_Verify_with\(|to_address\()')
NOEXCEPT = re.compile(r' noexcept(?=( /\* strengthened \*/)?( override)? *(\{|//|$))')
# What has to be found, per header: enough to notice a library that changed its shape.
EXPECT = {
    'vector': ('reference operator[](', 'reference front(', 'void pop_back(', 'reference operator*('),
    'deque': ('reference operator[](', 'reference front(', 'void pop_front(', 'reference operator*('),
    'list': ('reference front(', 'reference operator*(', 'operator++()', 'operator--()'),
    'xstring': ('reference operator[](', 'reference operator*('),
    'xtree': ('reference operator*(', 'operator++()', 'operator--()', 'iterator erase(const_iterator'),
}


def convert(name, text):
    out, stripped, levels, cls = [], [], 0, None
    for line in text.split('\n'):
        m = ITERATOR_CLASS.match(line)
        if m and not line.rstrip().endswith(';'):
            cls = m
        elif line.startswith('};'):
            cls = None
        if 'noexcept' in line and 'noexcept(' not in line and not line.lstrip().startswith('//') \
                and ' swap(' not in line:
            if '/* strengthened */' in line or (cls and ITERATOR_FUNC.search(line)):
                new = NOEXCEPT.sub('', line)
                if new != line:
                    stripped.append(line)
                    line = new
        if name in ('list', 'xtree') and re.match(r'#if _ITERATOR_DEBUG_LEVEL == 2\b', line):
            # The iterator classes, and the erase checks of the containers (their bodies test
            # _Isnil / the container only). The bookkeeping of level 2 (_Orphan_*, _Adopt_*)
            # stays off.
            if cls or erase_check(text, len(out)):
                line = line.replace('== 2', '>= 1')
                levels += 1
        out.append(line)
    for want in EXPECT.get(name, ()):
        if not any(want in s for s in stripped):
            sys.exit('gen_stl: <%s> has no "%s ... noexcept": the C++ library changed its shape, '
                     'tools\\gen_stl.py needs an update' % (name, want))
    if name in ('list', 'xtree') and levels < 5:
        sys.exit('gen_stl: <%s>: only %d checks of level 2 found' % (name, levels))
    return '\n'.join(out), len(stripped), levels


def erase_check(text, index):
    lines = text.split('\n')
    return 'erase' in lines[index + 1] and '_STL_VERIFY' in lines[index + 1]


# erase(end()) of a list / hash container is unchecked at every level: the check VC++ 2005 made.
ERASE = {
    'list': (r'    iterator erase\(const const_iterator _Where\)[^\n]*\{\n',
             '_Where._Ptr != _Mypair._Myval2._Myhead', 1),
    'xhash': (r'    iterator erase\((?:const_)?iterator _Plist\)[^\n]*\{\n',
              '_Plist._Ptr != _List._Mypair._Myval2._Myhead', 2),
}


def check_erase(name, text):
    pattern, cond, count = ERASE[name]
    text, n = re.subn(pattern, lambda m: m.group(0) + '#if _ITERATOR_DEBUG_LEVEL >= 1\n'
                      '        _STL_VERIFY(%s, "cannot erase end() iterator");\n#endif\n' % cond,
                      text)
    if n != count:
        sys.exit('gen_stl: <%s>: erase(iterator) found %d times instead of %d: the C++ library '
                 'changed its shape, tools\\gen_stl.py needs an update' % (name, n, count))
    return text


def write(tools_dir, out_dir):
    """tools_dir: the MSVC folder (VCToolsInstallDir). Writes only what changed."""
    inc = os.path.join(tools_dir, 'include')
    os.makedirs(out_dir, exist_ok=True)
    for name in HEADERS:
        with open(os.path.join(inc, name), encoding='utf-8', newline='') as f:
            text = f.read().replace('\r\n', '\n')
        text, stripped, levels = convert(name, text)
        if name in ERASE:
            text = check_erase(name, text)
        text = ('// Made by tools\\gen_stl.py from <%s> of %s: the checks throw. Do not edit.\n'
                % (name, os.path.basename(os.path.normpath(tools_dir)))) + text
        path = os.path.join(out_dir, name)
        try:
            with open(path, encoding='utf-8', newline='') as f:
                if f.read() == text:
                    continue
        except OSError:
            pass
        with open(path, 'w', encoding='utf-8', newline='\n') as f:
            f.write(text)
        print('gen_stl: wrote %s (%d noexcept removed, %d checks switched on)'
              % (path, stripped, levels))


if __name__ == '__main__':
    if len(sys.argv) != 3:
        sys.exit('gen_stl.py <VCToolsInstallDir> <output folder>')
    write(sys.argv[1], sys.argv[2])
