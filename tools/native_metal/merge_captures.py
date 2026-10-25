#!/usr/bin/env python3
"""Merge local native captures, rejecting conflicting program/ABI contents."""
import argparse
import json
import shutil
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--output', type=Path, required=True)
parser.add_argument('captures', type=Path, nargs='+')
args = parser.parse_args()
if args.output.exists():
    parser.error('output must be a new directory')
files = {}
pairs = {}
for capture in args.captures:
    # Read complete newline-terminated records only if a capture is still live.
    manifest = (capture/'manifest.jsonl').read_text()
    required = set()
    for line in manifest.splitlines(keepends=True):
        if not line.endswith('\n'):
            continue
        record = json.loads(line)
        key = record['vs'], record['ps']
        if key in pairs and record != pairs[key]:
            raise ValueError(f'conflicting manifest pair: {key}')
        pairs[key] = record
        for stage in ('vs', 'ps'):
            identity = record[stage]
            if identity == '0000000000000000':
                continue
            required.add(('shaders', f'{stage}-{identity}.bin'))
            for kind in ('interpolators', 'definitions') + (('elements',) if stage == 'vs' else ()):
                required.add(('metadata', f'{stage}-{kind}-{identity}.bin'))
    # Capture publishes a record only after closing all of its program files.
    # Ignore unreferenced files that a live writer may still be filling.
    for directory, name in sorted(required):
        source = capture/directory/name
        key = directory, name
        if key in files and source.read_bytes() != files[key].read_bytes():
            raise ValueError(f'conflicting capture file: {key}')
        files[key] = source
args.output.mkdir(parents=True)
for (directory, name), source in sorted(files.items()):
    target = args.output/directory/name
    target.parent.mkdir(exist_ok=True)
    shutil.copy2(source, target)
(args.output/'manifest.jsonl').write_text(''.join(
    json.dumps(record, separators=(',', ':'))+'\n' for _, record in sorted(pairs.items())))
print(f'Merged {len(pairs)} pairs, {len(files)} program/ABI files into {args.output}')
