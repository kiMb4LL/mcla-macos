#!/usr/bin/env python3
"""Reject truncated Xenos captures before passing them to the shader compiler."""
import argparse
import json
import struct
from pathlib import Path

EXEC = {1, 2, 3, 4, 5, 6, 13, 14}
END = {2, 4, 6, 14}

def audit(code):
    if not code or len(code) % 12:
        raise ValueError('microcode is not a nonempty instruction array')
    limit = len(code)
    cursor = 0
    blocks = []
    ends = 0
    while cursor < limit:
        if cursor + 12 > len(code):
            raise ValueError('truncated control flow')
        a, b, c = struct.unpack_from('>III', code, cursor)
        for low, high in ((a, b & 0xFFFF), ((b >> 16) | ((c << 16) & 0xFFFFFFFF), c >> 16)):
            op = high >> 12 & 15
            if op in EXEC:
                address, count = low & 4095, low >> 12 & 7
                if address:
                    limit = min(limit, address * 12)
                if count > 6 or (address + count) * 12 > len(code):
                    raise ValueError(f'exec target {address}+{count} exceeds {len(code)} bytes')
                blocks.append((address * 12, count * 12))
                ends += op in END
        cursor += 12
    if cursor != limit or not ends:
        raise ValueError('invalid control-flow boundary or missing end instruction')
    if any(count and address < limit for address, count in blocks):
        raise ValueError('exec block overlaps control flow')

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('capture', type=Path)
    args = parser.parse_args()
    failures = []
    paths = sorted((args.capture / 'shaders').glob('*.bin'))
    for path in paths:
        try:
            audit(path.read_bytes())
        except ValueError as error:
            failures.append({'shader': path.name, 'error': str(error)})
    print(json.dumps({'programs': len(paths), 'failures': failures}, indent=2))
    raise SystemExit(1 if failures or not paths else 0)
