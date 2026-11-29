#!/usr/bin/env python3
"""Package complete sources and a previously compiled x64 app, using the standard library."""
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED
import argparse
import hashlib
import json
import re
import shutil
import struct


def source_files(root):
    for path in sorted(root.rglob('*')):
        if not path.is_file() or path.name == ".git":
            continue
        # Only exclude directories. File names such as build-cross.sh MUST be kept.
        parents = path.relative_to(root).parts[:-1]
        if any(p.startswith('build') or p in {'.git', '.vs', '__pycache__'} for p in parents):
            continue
        yield path


def verify_executable(path):
    data = path.read_bytes()
    if len(data) < 256 or data[:2] != b'MZ':
        raise ValueError('Expected a compiled Windows executable')
    pe = struct.unpack_from('<I', data, 0x3C)[0]
    if pe + 94 > len(data) or data[pe:pe + 4] != b'PE\0\0':
        raise ValueError('Invalid PE header')
    machine = struct.unpack_from('<H', data, pe + 4)[0]
    magic = struct.unpack_from('<H', data, pe + 24)[0]
    subsystem = struct.unpack_from('<H', data, pe + 24 + 68)[0]
    if (machine, magic, subsystem) != (0x8664, 0x20B, 2):
        raise ValueError('Expected a Windows x64 GUI executable')
    if b'asInvoker' not in data or b'PerMonitorV2' not in data:
        raise ValueError('Expected the embedded application manifest')
    return hashlib.sha256(data).hexdigest()


def main():
    root = Path(__file__).resolve().parent.parent
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--exe', type=Path, default=root / 'build-cross/WinIsland.exe')
    parser.add_argument('--output', type=Path, default=root.parent / 'deliverables')
    args = parser.parse_args()
    output = args.output.resolve()
    if output == root or root in output.parents:
        raise ValueError('Put release output outside the source directory')
    output.mkdir(parents=True, exist_ok=True)
    match = re.search(r'project\(WinIsland VERSION ([0-9.]+)', (root / 'CMakeLists.txt').read_text())
    if not match:
        raise ValueError('Project version not found')
    version = match[1]
    tag = version.removesuffix('.0')
    exe_hash = verify_executable(args.exe)
    files = list(source_files(root))
    names = {p.relative_to(root).as_posix() for p in files}
    required = {
        'LICENSE', 'docs/INSTALL.md', 'docs/PRIVACY.md',
        'packaging/WinIsland.iss', 'scripts/build-setup.ps1',
        'scripts/test-setup.ps1', 'scripts/package-public-release.py',
        'CMakeLists.txt', 'HANDOFF.md', 'README.md', 'AGENTS.md',
        'scripts/build-cross.sh', 'scripts/build-windows.ps1', 'scripts/test-core.sh',
        'scripts/package-release.py', 'src/main.cpp', 'src/platform/MediaService.cpp',
        'src/platform/WinIsland.manifest', 'docs/ORIGINAL_PLAN.md',
        'third_party/cppwinrt/winrt/Windows.Media.Control.h',
        'third_party/cppwinrt/winrt/base.h', 'THIRD_PARTY_NOTICES.txt',
        'src/platform/NotificationService.cpp', 'src/modules/NotificationQueue.hpp',
        'scripts/build-msix.ps1', 'packaging/AppxManifest.xml',
        'scripts/build-dev-package.ps1', 'scripts/install-dev-package.ps1',
        'scripts/notification-diagnostics.ps1', 'scripts/test-msix-install.ps1',
        'third_party/cppwinrt/winrt/Windows.Data.Xml.Dom.h',
        'packaging/Assets/StoreLogo.png', 'packaging/Assets/Square44x44Logo.png',
        'packaging/Assets/Square150x150Logo.png',
        'src/ui/FontCatalog.hpp', 'src/ui/FontLoader.hpp',
        'src/ui/ActivityPresentation.hpp', 'src/ui/IslandMotion.hpp', 'assets/fonts/README.md',
        'src/ui/Navigation.hpp', 'src/ui/Visibility.hpp', 'src/platform/HoverSensor.hpp',
        'src/modules/MediaSelection.hpp', 'tests/NavigationTests.cpp', 'tests/SensorTests.cpp', 'docs/SMART_NAVIGATION.md',
    }
    if not required <= names:
        raise ValueError(f'Missing source deliverables: {sorted(required - names)}')
    source = output / f'WinIsland_source_v{tag}.zip'
    app = output / f'WinIsland_windows_x64_v{tag}.zip'
    handoff = output / 'WinIsland_HANDOFF.md'
    with ZipFile(source, 'w', ZIP_DEFLATED) as archive:
        for path in files:
            archive.write(path, Path('WinIsland') / path.relative_to(root))
    with ZipFile(source) as archive:
        if archive.testzip() is not None:
            raise ValueError('Source archive failed integrity check')
        for required_name in required:
            archive.getinfo('WinIsland/' + required_name)
        if any(p.startswith('WinIsland/build-') for p in archive.namelist()):
            raise ValueError('Source archive contains build output')
    with ZipFile(app, 'w', ZIP_DEFLATED) as archive:
        archive.write(args.exe, 'WinIsland.exe')
        archive.write(root / 'docs/START_HERE.md', 'START_HERE.md')
        archive.write(root / 'THIRD_PARTY_NOTICES.txt', 'THIRD_PARTY_NOTICES.txt')
        archive.write(root / 'LICENSE', 'LICENSE')
        archive.write(root / 'docs/INSTALL.md', 'INSTALL.md')
        archive.write(root / 'docs/PRIVACY.md', 'PRIVACY.md')
        # Preserve the app-local fonts accompanying this executable, including its instructions.
        for folder in ['assets/fonts', 'fonts']:
            for path in sorted((args.exe.resolve().parent / folder).glob('*')):
                if path.is_file() and path.suffix.lower() in {'.otf', '.ttf', '.md'}:
                    archive.write(path, str(Path(folder) / path.name))
        for name in ['PINS_AND_SHELF.md', 'NOTIFICATIONS_AND_PACKAGING.md', 'WINDOWS_CHECKLIST.md', 'BUILD_VERIFICATION.md', 'FLUID_MOTION.md', 'SMART_NAVIGATION.md']:
            archive.write(root / 'docs' / name, name)
    with ZipFile(app) as archive:
        if archive.testzip() is not None:
            raise ValueError('App archive failed integrity check')
        if hashlib.sha256(archive.read('WinIsland.exe')).hexdigest() != exe_hash:
            raise ValueError('Packaged executable differs from the compiled executable')
    shutil.copyfile(root / 'HANDOFF.md', handoff)
    with ZipFile(source) as archive:
        if archive.read('WinIsland/HANDOFF.md') != handoff.read_bytes():
            raise ValueError('Handoff mismatch')
    checksums = {p.name: hashlib.sha256(p.read_bytes()).hexdigest() for p in [app, source, handoff]}
    checksums['WinIsland.exe'] = exe_hash
    (output / f'WinIsland_checksums_v{tag}.json').write_text(json.dumps(checksums, indent=2) + '\n')
    print(json.dumps({'version': version, 'source_files': len(files),
                      'artifacts': [{'name': p.name, 'bytes': p.stat().st_size} for p in [app, source, handoff]],
                      'build_scripts_present': True, 'archives_verified': True,
                      'exe_sha256': exe_hash}, indent=2))


if __name__ == '__main__':
    main()
