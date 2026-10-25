#!/usr/bin/env python3
"""Build the pinned MCLA shader-source tools using macOS Command Line Tools."""
from pathlib import Path
import argparse
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[2]
PIN = '90eb2d9cf334cdef3aacc64aee035ed07ee65407'
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--reference', type=Path, default=ROOT.parent / 'mcla-4ios')
args = parser.parse_args()
reference = args.reference.resolve()
actual = subprocess.check_output(['git', '-C', str(reference), 'rev-parse', 'HEAD'], text=True).strip()
if actual != PIN:
    raise SystemExit(f'Expected MCLA-4iOS {PIN}, found {actual}')
output = ROOT / 'out/native-metal'
source = output / 'compiler-source-clean'
tools = output / 'tools'
source.mkdir(parents=True, exist_ok=True)
tools.mkdir(parents=True, exist_ok=True)
# The source-emission CLI does not call DXC, smolv, xxhash or zstd. Remove only
# those unused umbrella includes; keep the pinned translator unchanged.
for path in (reference / 'tools/mcla-xenosrecomp').iterdir():
    if path.is_file():
        shutil.copy2(path, source / path.name)
pch = source / 'pch.h'
text = pch.read_text()
for name in ('dxcapi.h', 'smolv.h', 'xxhash.h', 'zstd.h'):
    text = text.replace(f'#include <{name}>\n', '')
pch.write_text(text.replace('#include <fmt/core.h>', '#include <fmt/format.h>'))
sdk = subprocess.check_output(['xcrun', '--sdk', 'macosx', '--show-sdk-path'], text=True).strip()
base = ['xcrun', 'clang++', '-std=c++20', '-O2', '-isysroot', sdk]
subprocess.run(base + ['-fms-extensions', '-DGTA4_RECOMP', '-DFMT_HEADER_ONLY',
    '-Wno-switch', '-Wno-unused-variable', '-Wno-null-arithmetic',
    '-I', str(ROOT / 'third_party/rexglue-sdk/out/install/mac-arm64/include'),
    '-include', str(pch), str(source / 'shader_recompiler.cpp'), str(source / 'main.cpp'),
    '-o', str(tools / 'mcla-xenosrecomp')], check=True)
for name in ('mcla_shader_containers', 'patch_mcla_shader_abi'):
    subprocess.run(base + [str(reference / 'tools' / (name + '.cpp')),
                          '-o', str(tools / name)], check=True)
subprocess.run(base + ['-fobjc-arc', '-mmacosx-version-min=14.0',
    str(Path(__file__).with_name('validate_shaders.mm')),
    '-framework', 'Foundation', '-framework', 'Metal',
    '-o', str(tools / 'validate_shaders')], check=True)
print(f'Native shader tools ready: {tools}')
