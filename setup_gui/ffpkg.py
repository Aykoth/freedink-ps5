"""Build a read-only ShadowMountPlus UFS2 application image (no user data)."""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
from dotnet_runtime import provision_dotnet

TITLE = 'PPSA89215'
FILES = ('eboot.bin', 'sce_module/libc.prx', 'sce_sys/param.json',
         'sce_sys/icon0.png', 'sce_sys/pic0.dds', 'sce_sys/pic1.dds')


def build_ffpkg(title_dir, output, tool, dotnet=None):
    title_dir, output, tool = map(lambda p: Path(p).expanduser().resolve(),
                                  (title_dir, output, tool))
    if output.suffix.lower() != '.ffpkg' or title_dir in output.parents:
        raise ValueError('Choose an .ffpkg output outside the application directory')
    dotnet = dotnet or provision_dotnet()
    if not tool.is_file() or not shutil.which(dotnet):
        raise FileNotFoundError('UFS2Tool.dll and dotnet are required')
    for name in FILES:
        p = title_dir / name
        if not p.is_file() or not p.stat().st_size:
            raise FileNotFoundError(p)
    if json.loads((title_dir / 'sce_sys/param.json').read_text())['titleId'] != TITLE:
        raise ValueError('Incorrect application title ID')
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='.freedink-ffpkg-', dir=output.parent) as tmp:
        stage = Path(tmp) / 'app0'
        for name in sorted(p.relative_to(title_dir).as_posix() for p in title_dir.rglob('*') if p.is_file()):
            dst = stage / name
            dst.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(title_dir / name, dst)
        for directory in [stage, *stage.rglob('*')]:
            if directory.is_dir():
                directory.chmod(0o777)
        image = Path(tmp) / 'image.ffpkg'
        subprocess.run([dotnet, str(tool), 'newfs', '-O', '2', '-b', '65536',
                        '-f', '65536', '-m', '0', '-S', '4096', '-i', '4096',
                        '-D', str(stage), str(image)], check=True)
        check = subprocess.run([dotnet, str(tool), 'fsck_ufs', '-nf', str(image)],
                               capture_output=True, text=True, check=True)
        if 'is clean' not in check.stdout:
            raise RuntimeError('UFS2 integrity check failed: ' + check.stdout + check.stderr)
        os.replace(image, output)
    return output


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('title_dir')
    parser.add_argument('output')
    parser.add_argument('--tool', required=True)
    args = parser.parse_args()
    print(build_ffpkg(args.title_dir, args.output, args.tool))
