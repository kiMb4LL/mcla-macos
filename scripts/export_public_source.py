#!/usr/bin/env python3
"""Export tracked source, not game data, binary artifacts or local Git history."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]
TOP = {'.gitattributes', '.gitignore', '.recomp.json', 'CMakeLists.txt',
       'CMakePresets.json', 'CREDITS.md', 'LICENSE', 'README.md', 'PUBLIC_BUILD.md',
       'mcla_manifest.toml'}
DIRS = {'src', 'scripts', 'tools', 'config', 'patches', 'tests', 'docs', 'ps5'}
TEXT_EXT = {'.md','.txt','.h','.hpp','.cpp','.mm','.c','.py','.sh','.ps1',
            '.toml','.json','.cmake','.patch','.yml','.yaml','.cfg','.ini','.s','.swift'}
BAD = re.compile(r'-----BEGIN (?:[A-Z]+ )?PRIVATE KEY-----|github_pat_[A-Za-z0-9_]{20,}|gh[pousr]_[A-Za-z0-9]{20,}' + r'|/' + r'Users/[^/\s]+/')

def checked_files():
    paths = subprocess.check_output(['git','ls-files','-z'],cwd=ROOT).decode().split('\0')
    selected = []
    excluded = []
    for name in sorted(filter(None, paths)):
        if name == 'PUBLIC_SOURCE_MANIFEST.json':
            continue  # Regenerate the manifest; do not hash it into itself.
        path=Path(name)
        if name.startswith('docs/images/'):
            excluded.append(name); continue
        if path.is_absolute() or '..' in path.parts:
            raise ValueError(f'unsafe path: {name}')
        if name != 'generated/rexglue.cmake' and name not in TOP:
            if path.parts[0] not in DIRS or (path.suffix.lower() not in TEXT_EXT
                    and not any(word in path.name.upper() for word in ('LICENSE','COPYING','NOTICE'))):
                raise ValueError(f'unexpected public file: {name}')
        source=ROOT/path
        if source.is_symlink() or not source.is_file():
            raise ValueError(f'not a regular source file: {name}')
        data=source.read_bytes(); text=data.decode('utf-8')
        if '\0' in text or BAD.search(text):
            raise ValueError(f'binary/private content detected: {name}')
        # Match the repository's text=auto normalization, so manifest hashes
        # also verify after a GitHub source archive / fresh checkout.
        data=data.replace(b'\r\n',b'\n')
        selected.append((name,data,source.stat().st_mode & 0o777))
    return selected,excluded

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output',type=Path,required=True)
    args=parser.parse_args()
    if args.output.exists():parser.error('output must be a new directory')
    files,excluded=checked_files()
    if not files:raise ValueError('empty source export')
    args.output.mkdir(parents=True)
    hashes={}
    for name,data,mode in files:
        target=args.output/name;target.parent.mkdir(parents=True,exist_ok=True)
        target.write_bytes(data);target.chmod(mode)
        hashes[name]=hashlib.sha256(data).hexdigest()
    manifest={'project':'mcla-macos','version':'0.8.0','build':22,
              'content':'source only; no local Git history or game artifacts',
              'file_count':len(files),'excluded_artwork':excluded,'sha256':hashes}
    (args.output/'PUBLIC_SOURCE_MANIFEST.json').write_text(json.dumps(manifest,indent=2)+'\n')
    print(f'Exported {len(files)} checked text source files; excluded {len(excluded)} artwork files')

if __name__=='__main__':main()
