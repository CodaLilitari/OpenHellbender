#!/usr/bin/env python3
"""Build OpenHellbender for x64 Windows, from Windows or Linux.

    py -3 -m pip install --user ziglang==0.17.1 cmake ninja
    py -3 tools/build_windows.py

The default is the standalone engine, in ../build-standalone-windows.
The optional --recompiled host needs pcrecomp and a lift (tools/catalog.py
and run_lift.py). It still goes in build-windows/hellbender.exe.

zig brings the C compiler (clang), its linker, and Windows' headers and
libraries (mingw-w64's), so the same command builds the same program on Linux,
where Wine can try it. SDL3 and SDL3_ttf are fetched and built in
(cmake/sdl3.cmake).

    --standalone         our own program (default)
    --recompiled         the optional, lifted game
    --build DIR          build directory
    --zig PATH           a zig that is not the Python package's
    --define NAME=VALUE  one more -D for CMake; may be given again
    --install            install the packages that are missing, with pip
    --check              only say whether the tools are there (exit code 0)
    --ask-again          ask zig what SDL's configure wants to know, which
                         takes minutes, and write the answers down
                         (cmake/zig-windows-checks.cmake): after changing
                         zig's version here or SDL's in cmake/sdl3.cmake
"""
import argparse
import importlib.util
import os
import re
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ZIG_VERSION = '0.17.1'
PACKAGES = {'ziglang': 'ziglang==' + ZIG_VERSION, 'cmake': 'cmake', 'ninja': 'ninja'}
CHECKS = os.path.join(ROOT, 'cmake', 'zig-windows-checks.cmake')
EXE = '.exe' if os.name == 'nt' else ''


def package_dir(name):
    """Where a Python package is, without importing it."""
    spec = importlib.util.find_spec(name)
    return list(spec.submodule_search_locations)[0] if spec and spec.submodule_search_locations else None


def find(name, given=None):
    """A tool's path: the one given, the Python package's, else one on PATH."""
    if given:
        return shutil.which(given)
    where = package_dir('ziglang' if name == 'zig' else name)
    if where:
        # In the package, or (ninja) with the programs pip installed: Scripts
        # beside site-packages for one user, beside Lib for all; bin on Linux.
        for d in ('.', 'data/bin', '../../Scripts', '../../../Scripts', '../../../../bin', '../../../bin'):
            path = os.path.normpath(os.path.join(where, d, name + EXE))
            if os.path.isfile(path):
                return path
    return shutil.which(name)


def tools(given_zig):
    return {name: find(name, given_zig if name == 'zig' else None) for name in ('zig', 'cmake', 'ninja')}


def answers(cache):
    """SDL's questions and zig's answers, out of a CMakeCache.txt."""
    yes, no = [], []
    for line in open(cache, encoding='utf-8', errors='replace'):
        m = re.match(r'((?:HAVE|LIBC|COMPILER_SUPPORTS|LINKER_SUPPORTS)_\w+):INTERNAL=(.*)$', line.rstrip('\n'))
        if m:
            (yes if m.group(2) == '1' else no).append(m.group(1))
    return sorted(yes), sorted(no)


def write_answers(cache):
    def block(names, value):
        lines, line = [], ' '
        for n in names:
            if len(line) + len(n) > 98:
                lines.append(line)
                line = ' '
            line += ' ' + n
        return ('foreach(answer\n%s)\n  set(${answer} %s CACHE INTERNAL "zig %s: answered in advance")\nendforeach()\n'
                % ('\n'.join(lines + [line]), value, ZIG_VERSION))
    yes, no = answers(cache)
    with open(CHECKS, 'w', encoding='utf-8', newline='\n') as f:
        f.write('# What SDL\'s configure asks the compiler, answered in advance: each question is a\n'
                '# program to build, and zig %s takes minutes over them all. Written by\n'
                '# tools/build_windows.py --ask-again, and used with that zig alone.\n' % ZIG_VERSION)
        f.write(block(yes, '1'))
        f.write(block(no, '""'))
    print('%s: %d yes, %d no' % (os.path.relpath(CHECKS, ROOT), len(yes), len(no)))


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    which = p.add_mutually_exclusive_group()
    which.add_argument('--standalone', dest='standalone', action='store_true', default=True)
    which.add_argument('--recompiled', dest='standalone', action='store_false')
    p.add_argument('--build')
    p.add_argument('--zig')
    p.add_argument('--define', action='append', default=[], metavar='NAME=VALUE')
    p.add_argument('--install', action='store_true')
    p.add_argument('--check', action='store_true')
    p.add_argument('--ask-again', action='store_true')
    a = p.parse_args()

    have = tools(a.zig)
    missing = [PACKAGES['ziglang' if n == 'zig' else n] for n, path in have.items() if not path]
    if missing and a.install:
        command = [sys.executable, '-m', 'pip', 'install']
        if sys.prefix == sys.base_prefix:           # not a virtual environment
            command.append('--user')
        if subprocess.call(command + missing):
            return 1
        importlib.invalidate_caches()
        import site
        if site.getusersitepackages() not in sys.path:
            sys.path.append(site.getusersitepackages())
        have = tools(a.zig)
        missing = [n for n, path in have.items() if not path]
    if missing:
        sys.stderr.write('missing: %s\n  %s -m pip install --user %s\n'
                         % (', '.join(missing), os.path.basename(sys.executable), ' '.join(missing)))
        return 1
    version = subprocess.run([have['zig'], 'version'], stdout=subprocess.PIPE, text=True).stdout.strip()
    print('zig %s, %s, %s' % (version, have['cmake'], have['ninja']))
    if a.check:
        return 0

    build = os.path.abspath(a.build or os.path.join(ROOT, '../build-standalone-windows' if a.standalone else 'build-windows'))
    if a.standalone and (os.path.normcase(os.path.realpath(build)) + os.sep).startswith(
            os.path.normcase(os.path.realpath(ROOT)) + os.sep):
        p.error('Choose an external build directory for the standalone program.')
    slash = lambda path: path.replace('\\', '/')
    env = dict(os.environ)
    # zig keeps what it compiled; here it goes when the build folder goes.
    env['ZIG_GLOBAL_CACHE_DIR'] = env['ZIG_LOCAL_CACHE_DIR'] = os.path.join(build, 'zig-cache')
    configure = [have['cmake'], '-S', ROOT, '-B', build, '-G', 'Ninja',
                 '-DCMAKE_MAKE_PROGRAM=' + slash(have['ninja']),
                 '-DCMAKE_TOOLCHAIN_FILE=' + slash(os.path.join(ROOT, 'cmake', 'zig-windows.cmake')),
                 '-DOHB_ZIG=' + slash(have['zig'])]
    if not a.standalone:
        pcrecomp = os.environ.get('PCRECOMP') or os.path.join(os.path.dirname(ROOT), 'pcrecomp')
        configure.append('-DPCRECOMP=' + slash(os.path.abspath(pcrecomp)))
    if a.ask_again:
        if os.path.exists(build) and os.listdir(build):
            p.error('--ask-again needs an empty --build directory')
    elif version == ZIG_VERSION and os.path.isfile(CHECKS):
        configure[1:1] = ['-C', CHECKS]
    configure.append('-DOHB_STANDALONE=' + ('ON' if a.standalone else 'OFF'))
    configure += ['-D' + d for d in a.define]
    if subprocess.call(configure, env=env):
        return 1
    if a.ask_again:
        write_answers(os.path.join(build, 'CMakeCache.txt'))
    return subprocess.call([have['cmake'], '--build', build], env=env)


if __name__ == '__main__':
    sys.exit(main())
