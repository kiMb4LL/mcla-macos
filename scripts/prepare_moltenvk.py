#!/usr/bin/env python3
"""Prepare the official, checksum-pinned MoltenVK macOS runtime locally."""
import hashlib
import os
import sys
import tarfile
import urllib.request
from pathlib import Path

VERSION = '1.4.2'
URL = f'https://github.com/KhronosGroup/MoltenVK/releases/download/v{VERSION}/MoltenVK-macos.tar'
ARCHIVE_SHA256 = 'f95765a6229cb7b915990a2890ce12ebe36a730b021545d3d52ae69ce4c4024e'
LIBRARY_SHA256 = 'aef00b13bcc808adf15b85bef9ae67393d92be7ed5dfe41cad16fa809e4a4c5f'
LIBRARY = 'MoltenVK/MoltenVK/dynamic/dylib/macOS/libMoltenVK.dylib'


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest() if hasattr(hashlib, 'file_digest') else hashlib.sha256(stream.read()).hexdigest()


def prepare(directory):
    directory.mkdir(parents=True, exist_ok=True)
    archive = directory / f'MoltenVK-macos-{VERSION}.tar'
    if not archive.exists():
        partial = archive.with_suffix('.download')
        print(f'Downloading official MoltenVK {VERSION}', flush=True)
        try:
            urllib.request.urlretrieve(URL, partial)
            if digest(partial) != ARCHIVE_SHA256:
                raise RuntimeError('MoltenVK archive checksum mismatch')
            os.replace(partial, archive)
        finally:
            partial.unlink(missing_ok=True)
    if digest(archive) != ARCHIVE_SHA256:
        raise RuntimeError(f'MoltenVK archive checksum mismatch: {archive}')
    target = directory / f'moltenvk-{VERSION}'
    library = target / LIBRARY
    if not library.exists() or digest(library) != LIBRARY_SHA256:
        with tarfile.open(archive) as source:
            # Extract known regular files only; never follow archive paths/symlinks.
            for name in (LIBRARY, 'MoltenVK/LICENSE'):
                member = source.getmember(name)
                if not member.isfile():
                    raise RuntimeError(f'Expected regular archive member: {name}')
                destination = target / name
                destination.parent.mkdir(parents=True, exist_ok=True)
                temporary = destination.with_suffix('.tmp')
                temporary.write_bytes(source.extractfile(member).read())
                if name == LIBRARY and digest(temporary) != LIBRARY_SHA256:
                    raise RuntimeError('MoltenVK library checksum mismatch')
                temporary.chmod(0o755 if name == LIBRARY else 0o644)
                os.replace(temporary, destination)
    print(f'MoltenVK {VERSION} verified: {library}')


if __name__ == '__main__':
    try:
        prepare(Path(sys.argv[1]).resolve())
    except Exception as error:
        print(f'error: {error}', file=sys.stderr)
        sys.exit(1)
