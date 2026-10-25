#!/usr/bin/env python3
"""Package a private, self-contained Apple Silicon Metal beta from local inputs."""
import argparse
import hashlib
import json
import plistlib
import shutil
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

def run(*args):
    subprocess.run([str(a) for a in args], check=True)

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--build', type=Path, default=ROOT/'out/build/mac-arm64-release')
    parser.add_argument('--shaders', type=Path, default=None)
    parser.add_argument('--game', type=Path, default=ROOT/'game')
    parser.add_argument('--icon', type=Path)
    parser.add_argument('--version', default='0.8.0')
    parser.add_argument('--build-number', default='22')
    parser.add_argument('--release-label', default='Beta 8')
    parser.add_argument('--native-display', action=argparse.BooleanOptionalAction, default=True)
    args = parser.parse_args()
    if args.shaders is None:
        cache=(args.build/'CMakeCache.txt').read_text()
        entry=next((line.split('=',1)[1] for line in cache.splitlines()
                    if line.startswith('MCLA_METAL_SHADER_DIR:PATH=')),None)
        if not entry:parser.error('build cache has no prepared shader directory')
        args.shaders=Path(entry)
    app = args.output.resolve()
    if app.suffix != '.app' or app.exists():
        parser.error('output must be a new .app path (existing bundles are never overwritten)')
    for item in [args.build/'mcla', args.build/'librexruntime.dylib',
                 args.game/'default.xex', args.shaders/'mcla_metal_shader_info.h']:
        if not item.is_file():
            parser.error(f'missing input: {item}')
    cache = (args.build/'CMakeCache.txt').read_text()
    if 'MCLA_NATIVE_METAL:BOOL=ON' not in cache:
        parser.error('the executable must be built with native Metal enabled')
    contents = app/'Contents'
    macos, frameworks, resources = [contents/name for name in ('MacOS','Frameworks','Resources')]
    for directory in (macos, frameworks, resources):
        directory.mkdir(parents=True)
    shutil.copy2(args.build/'mcla', macos/'mcla')
    shutil.copy2(args.build/'librexruntime.dylib', frameworks/'librexruntime.dylib')
    run('install_name_tool', '-add_rpath', '@executable_path/../Frameworks', macos/'mcla')
    shaders = resources/'MCLAMetalShaders'
    shaders.mkdir()
    for source in sorted(args.shaders.glob('*.metal')):
        shutil.copy2(source, shaders/source.name)
    if not any(shaders.iterdir()):
        raise RuntimeError('no prepared Metal shaders')
    # APFS clones give this bundle independent files without duplicating blocks.
    # Fall back to a normal copy when the destination filesystem cannot clone.
    copied = subprocess.run(['cp','-cR',str(args.game),str(resources/'game')])
    if copied.returncode:
        shutil.rmtree(resources/'game', ignore_errors=True)
        shutil.copytree(args.game, resources/'game')
    shutil.copy2(ROOT/'config/gamecontrollerdb.txt', resources/'gamecontrollerdb.txt')
    licenses = resources/'Licenses'
    shutil.copytree(ROOT/'config/licenses', licenses)
    for source in [ROOT/'LICENSE', ROOT/'CREDITS.md',
                   ROOT/'tools/native_metal/LICENSE-XenosRecomp.md', ROOT/'src/native_metal/UPSTREAM.txt',
                   ROOT/'src/native_metal/renderer/LICENSE-MCLA-4iOS',
                   ROOT/'src/native_metal/renderer/LICENSE-ReXGlue']:
        shutil.copy2(source, licenses/source.name)
    shutil.copy2(ROOT/'src/native_metal/renderer/postfx/smaa/LICENSE.txt', licenses/'SMAA-LICENSE.txt')
    sdk = ROOT/'third_party/rexglue-sdk'
    shutil.copy2(sdk/'LICENSE', licenses/'ReXGlue-SDK-LICENSE')
    for source in (sdk/'thirdparty').rglob('*'):
        if source.is_file() and source.name.upper().startswith(('LICENSE','COPYING','NOTICE')):
            relative = source.relative_to(sdk/'thirdparty')
            target = licenses/'SDK-ThirdParty'/relative
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(source, target)
    info = dict(CFBundleExecutable='mcla', CFBundleIdentifier='local.mcla.metal.beta',
                CFBundleName='MCLA Metal Beta', CFBundleDisplayName='MCLA Metal Beta',
                CFBundlePackageType='APPL', CFBundleShortVersionString=args.version,
                CFBundleVersion=args.build_number, LSMinimumSystemVersion='14.0',
                LSArchitecturePriority=['arm64'], NSHighResolutionCapable=True,
                NSPrincipalClass='NSApplication', MCLAReleaseLabel=args.release_label,
                MCLANativeDisplay=args.native_display)
    if args.icon:
        shutil.copy2(args.icon, resources/'AppIcon.icns')
        info['CFBundleIconFile'] = 'AppIcon'
    with (contents/'Info.plist').open('wb') as stream:
        plistlib.dump(info, stream)
    (contents/'PkgInfo').write_bytes(b'APPL????')
    manifest = dict(version=args.version+'-beta', architecture='arm64', renderer='native Metal',
                    shader_count=len(list(shaders.glob('*.metal'))),
                    executable_before_signing_sha256=hashlib.sha256((macos/'mcla').read_bytes()).hexdigest(),
                    default_render_height=0, target_fps=60,
                    native_display_aspect=args.native_display,
                    game_data='private local copy; excluded from source packages')
    (resources/'beta-build.json').write_text(json.dumps(manifest, indent=2)+'\n')
    (resources/'Beta-Liesmich.txt').write_text(
        'MCLA Metal Beta '+args.version+' — Apple Silicon, macOS 14 oder neuer\n\n'
        'Start per Doppelklick. Nativer Metal-Renderer, '+
        ('natives Displayformat und physische Pixeldichte, ' if args.native_display else '16:9-Auflösung, ')+
        '60-FPS-Ziel, SDL/Xbox-Controller.\n'
        'Spielstände bleiben unter ~/.local/share/mcla erhalten.\n'
        'Einstellungen: ~/.local/share/mcla/metal-beta.toml\n'
        'Logs: ~/.local/share/mcla/logs/metal-beta.log\n\n'
        'Erster Start und neue Materialien können Shader-Ruckler verursachen. '
        'Der vorbereitete Shaderbestand deckt noch nicht alle Spielsituationen ab.\n'
        'Diese lokale Beta enthält deine extrahierten Spieldaten.\n')
    run('codesign', '--force', '--sign', '-', frameworks/'librexruntime.dylib')
    run('codesign', '--force', '--sign', '-', app)
    run('codesign', '--verify', '--deep', '--strict', app)
    print(app)

if __name__ == '__main__':
    main()
