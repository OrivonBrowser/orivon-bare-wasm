#!/bin/bash
# simde.sh <SIMDe source> <build folder>: beside SIMDe's x86 tests, a copy of each that runs them against this library's <xxxintrin.h>
# instead of SIMDe's own functions: map.h gives each SIMDe name to the intrinsic of the same name that the headers define.
set -eu
HERE=$(cd "$(dirname "$0")" && pwd); headers=$HERE/../include/compat/x86
bash "$HERE/prepare.sh" "$1" "$2"
{
  printf '#define %s\n' SIMDE_X86_{MMX,SSE,SSE2,SSE3,SSSE3,SSE4_1,SSE4_2}_NO_NATIVE
  printf '#include <immintrin.h>\n#include "simde/x86/sse4.2.h"\n'
  # SIMDe's 64-bit MMX type is not the headers' own, so the names that take or give one keep SIMDe's function.
  python3 -I - "$1/simde/x86" "$headers"/{x,e,p,t,s,n}mmintrin.h "$headers"/orivon-x86.h <<'NAMES'
import re, sys
names, mmx = set(), set()
for path in sys.argv[2:]:
    lines = open(path).read().split('\n')
    for at, line in enumerate(lines):
        for name in re.findall(r'(?:^|#define )(_mm_[a-z0-9_]+) *\(', line):
            names.add(name)
            if '__m64' in ' '.join(lines[max(at - 2, 0):at + 2]):
                mmx.add(name)
for file in ('mmx', 'sse', 'sse2', 'ssse3', 'sse4.1'):
    text = open(f'{sys.argv[1]}/{file}.h').read()
    for result, name, arguments in re.findall(r'\n([a-z0-9_ ]+)\nsimde(_mm_[a-z0-9_]+) *\(([^)]*)\)', text):
        if '__m64' in result + arguments:
            mmx.add(name)
for name in sorted(names - mmx):
    print(f'#undef simde{name}\n#define simde{name} {name}')
NAMES
} > "$1/orivon/map.h"
for file in sse sse2 sse3 ssse3 sse4.1 sse4.2; do echo "#include \"../test/x86/$file.c\"" > "$1/orivon/with-$file.c"; done
