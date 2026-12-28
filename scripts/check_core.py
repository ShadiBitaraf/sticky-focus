#!/usr/bin/env python3
"""Compile and test portable C++ without Qt/CMake. Build output stays temporary."""
import argparse
import os
from pathlib import Path
import platform
import shlex
import shutil
import subprocess
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument('--sanitize', action='store_true')
parser.add_argument('--benchmark', action='store_true')
parser.add_argument('--raw-csv', type=Path, help='Save every recorded benchmark sample to this path.')
args = parser.parse_args()
if args.sanitize and args.benchmark:
    parser.error('Run benchmarks separately from sanitizers.')
if args.raw_csv and not args.benchmark:
    parser.error('--raw-csv requires --benchmark.')
root = Path(__file__).resolve().parents[1]
compiler = shlex.split(os.environ.get('CXX', 'c++'))
if not compiler or not shutil.which(compiler[0]):
    raise SystemExit('No C++ compiler found. Install Command Line Tools on macOS or set CXX.')
flags = ['-std=c++17', '-Wall', '-Wextra', '-Wpedantic', '-Werror']
flags += ['-O1', '-g', '-fsanitize=address,undefined', '-fno-omit-frame-pointer'] if args.sanitize else ['-O2']
print('Platform: ' + platform.platform(), flush=True)
print(subprocess.check_output(compiler + ['--version'], text=True).splitlines()[0], flush=True)
print('Flags: ' + shlex.join(flags), flush=True)
sources = [root/'src/core/task_store.cpp', root/'src/core/focus_timer.cpp']
sources.append(root/('benchmarks/core_benchmark.cpp' if args.benchmark else 'tests/core_tests.cpp'))
with tempfile.TemporaryDirectory(prefix='sticky-focus-check-') as directory:
    binary = Path(directory)/'check'
    command = compiler + flags + ['-I', str(root/'src/core')] + [str(p) for p in sources] + ['-o', str(binary)]
    subprocess.run(command, check=True)
    run_command = [str(binary)]
    if args.raw_csv:
        args.raw_csv.parent.mkdir(parents=True, exist_ok=True)
        run_command.append(str(args.raw_csv.resolve()))
    subprocess.run(run_command, check=True)
