#!/usr/bin/env python3
"""Create the public download set from a built EXE and tested Setup."""
import argparse
import hashlib
from pathlib import Path
import re
import runpy
import shutil
from zipfile import ZipFile, ZIP_DEFLATED


def main():
    root = Path(__file__).resolve().parent.parent
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--exe', type=Path, required=True)
    parser.add_argument('--setup', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    version = re.search(r'project\(WinIsland VERSION ([0-9.]+)', (root / 'CMakeLists.txt').read_text())[1]
    verify = runpy.run_path(str(root / 'scripts/package-release.py'))['verify_executable']
    exe_hash = verify(args.exe)
    expected_setup = f'WinIsland-{version}-Setup-x64.exe'
    if args.setup.name != expected_setup or args.setup.read_bytes()[:2] != b'MZ':
        raise ValueError('Expected the versioned compiled Setup executable')
    output = args.output.resolve()
    if output == root or root in output.parents:
        raise ValueError('Keep public release output outside the source directory')
    output.mkdir(parents=True, exist_ok=True)
    setup = output / expected_setup
    shutil.copyfile(args.setup, setup)
    portable = output / f'WinIsland-{version}-Portable-x64.zip'
    documents = {
        'START_HERE.md': root / 'docs/START_HERE.md',
        'INSTALL.md': root / 'docs/INSTALL.md',
        'PRIVACY.md': root / 'docs/PRIVACY.md',
        'BUILD_VERIFICATION.md': root / 'docs/BUILD_VERIFICATION.md',
        'LICENSE': root / 'LICENSE',
        'THIRD_PARTY_NOTICES.txt': root / 'THIRD_PARTY_NOTICES.txt',
    }
    with ZipFile(portable, 'w', ZIP_DEFLATED) as archive:
        archive.write(args.exe, 'WinIsland.exe')
        for name, path in documents.items():
            archive.write(path, name)
    with ZipFile(portable) as archive:
        if archive.testzip() or hashlib.sha256(archive.read('WinIsland.exe')).hexdigest() != exe_hash:
            raise ValueError('Portable archive identity/integrity check failed')
        if set(archive.namelist()) != {'WinIsland.exe', *documents}:
            raise ValueError('Unexpected public download contents')
    checksums = ''.join(f'{hashlib.sha256(path.read_bytes()).hexdigest()}  {path.name}\n' for path in [setup, portable])
    (output / 'SHA256SUMS.txt').write_text(checksums, encoding='utf-8')
    print(f'Public downloads verified; executable SHA-256: {exe_hash}')


if __name__ == '__main__':
    main()
