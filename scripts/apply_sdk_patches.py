#!/usr/bin/env python3
"""Apply an ordered patch stack, accepting only an exact known prefix.

Later patches can change earlier patches' context. Compare complete files with
reconstructed states instead of reverse-checking individual patches in place.
"""
import re
import subprocess
import sys
import tempfile
from pathlib import Path


def run(args, cwd):
    return subprocess.run(args, cwd=cwd, check=True, capture_output=True)


def main():
    sdk = Path(sys.argv[1]).resolve()
    patches = [Path(arg).resolve() for arg in sys.argv[2:]]
    paths = sorted({match for patch in patches for match in
                    re.findall(r"^(?:--- a/|\+\+\+ b/)(.+)$", patch.read_text(), re.M)})
    if not patches or not paths or any(Path(p).is_absolute() or '..' in Path(p).parts for p in paths):
        raise RuntimeError('Invalid SDK patch paths')
    actual = {p: (sdk / p).read_bytes() if (sdk / p).exists() else None for p in paths}
    prefix = None
    with tempfile.TemporaryDirectory(prefix='mcla-sdk-patches-') as temporary:
        scratch = Path(temporary)
        for p in paths:
            result = subprocess.run(['git', 'show', f'HEAD:{p}'], cwd=sdk, capture_output=True)
            if result.returncode == 0:
                target = scratch / p
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes(result.stdout)
            else:
                tracked = run(['git', 'ls-tree', 'HEAD', '--', p], sdk).stdout
                if tracked:
                    raise RuntimeError(f'Cannot read SDK baseline: {p}')
        for count in range(len(patches) + 1):
            state = {p: (scratch / p).read_bytes() if (scratch / p).exists() else None for p in paths}
            if state == actual:
                prefix = count
            if count < len(patches):
                run(['git', 'apply', str(patches[count])], scratch)
        if prefix is None:
            changed = [p for p in paths if state[p] != actual[p]]
            raise RuntimeError('SDK does not match an exact patch-stack prefix; '
                               'preserving local changes. Differing files: ' + ', '.join(changed[:8]))
    for i, patch in enumerate(patches):
        if i < prefix:
            print(f'already applied: {patch.name}')
        else:
            run(['git', 'apply', str(patch)], sdk)
            print(f'applied: {patch.name}')


if __name__ == '__main__':
    try:
        main()
    except (RuntimeError, subprocess.CalledProcessError) as error:
        print(f'error: {error}', file=sys.stderr)
        if isinstance(error, subprocess.CalledProcessError):
            print(error.stderr.decode(errors='replace'), file=sys.stderr)
        sys.exit(1)
