"""Build and validate local release candidates; never publishes them."""
import argparse
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sdk', default=os.environ.get('LLVM_MOS_PATH',
                        'C:/llvm-mos' if os.name == 'nt' else '/opt/llvm-mos'))
    parser.add_argument('--mesen', required=True)
    args = parser.parse_args()

    def run(*command):
        subprocess.run([sys.executable, *command], cwd=ROOT, check=True)

    run('python/build.py', '--sdk', args.sdk)
    run('tests/run_tests.py')
    for variant in ('regular', 'ore50x'):
        run('scripts/run_mesen.py', '--mesen', args.mesen, '--variant', variant)
        run('scripts/test_game_audio.py', '--mesen', args.mesen, '--variant', variant)
    run('scripts/package_release.py')


if __name__ == '__main__':
    main()
