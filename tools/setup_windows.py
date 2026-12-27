#!/usr/bin/env python3
"""Build and open the standalone setup from a Windows source checkout."""
import argparse
import os
from pathlib import Path
import subprocess
import sys

from package_windows import DEFAULT_BUILD, ROOT, SETUP, package


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--build', type=Path, default=DEFAULT_BUILD, help='external build folder')
    p.add_argument('--install-tools', action='store_true', help='allow pip to install missing build tools')
    p.add_argument('--package-only', action='store_true', help='make the installer and ZIP without installing')
    p.add_argument('--define', action='append', default=[], metavar='NAME=VALUE', help='additional CMake setting')
    p.add_argument('--game-dir', '-GameDir', '-Game', type=Path)
    p.add_argument('--disc-dir', type=Path)
    p.add_argument('--install-dir', type=Path)
    p.add_argument('--quiet', '-Yes', action='store_true', help='no windows, shortcuts or launch')
    p.add_argument('--no-movies', action='store_true')
    a = p.parse_args()
    build = a.build.resolve()
    for folder in (build, a.install_dir.resolve() if a.install_dir else None):
        if folder and (ROOT == folder or ROOT in folder.parents):
            p.error('Choose a folder outside the source checkout.')
    if a.package_only and (a.game_dir or a.disc_dir or a.install_dir):
        p.error('--package-only needs no game or install folder.')
    os.environ.setdefault('CMAKE_BUILD_PARALLEL_LEVEL', '2')
    args = [sys.executable, '-B', ROOT / 'tools/build_windows.py', '--standalone', '--build', build,
            '--define', 'CMAKE_BUILD_TYPE=Release', '--define', 'OHB_SDL=build', '--define', 'OHB_WEBP=build',
            '--define', 'CMAKE_DISABLE_FIND_PACKAGE_Freetype=ON']
    if a.install_tools:
        args.append('--install')
    for setting in a.define:
        args.extend(['--define', setting])
    try:
        subprocess.run(args, check=True)
        package(build, build / 'package')
        if a.package_only:
            return 0
        setup = [build / 'package' / SETUP]
        for option in ('game-dir', 'disc-dir', 'install-dir'):
            value = getattr(a, option.replace('-', '_'))
            if value:
                setup.extend(['--' + option, value.resolve()])
        if a.quiet:
            setup.append('--quiet')
        if a.no_movies:
            setup.append('--no-movies')
        return subprocess.call(setup)
    except (OSError, ValueError, KeyError, subprocess.CalledProcessError) as error:
        p.exit(1, 'Setup stopped. ' + str(error) + '\n')


if __name__ == '__main__':
    sys.exit(main())
