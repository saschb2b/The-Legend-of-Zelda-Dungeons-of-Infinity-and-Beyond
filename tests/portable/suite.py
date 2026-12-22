"""Run the device suite in our own player, without a device. Install Xvfb to run it in the background."""
import argparse
import json
import os
import shutil
import subprocess
import tempfile
from pathlib import Path

import portable
from platforms import gmrunner
from tests.device.run_device import junit, summarize

BUILD = portable.ROOT / '.build'
# Each player gets its own display, because the game ignores input without the focus.
DISPLAY = ['xvfb-run', '-a'] if shutil.which('xvfb-run') else []


def game(folder, source):
    """Export the game and swap in another build of its code."""
    portable.export('desktop', folder, BUILD / 'port.zip')
    (folder / 'Beyond/data.win').write_bytes(gmrunner.adapt(source.read_bytes()))
    return (folder / 'Beyond').as_posix()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--runner', type=Path, default=BUILD / 'gmrunner/gmrunner')
    parser.add_argument('--game', type=Path, default=BUILD / 'runtime-tests.droid')
    parser.add_argument('--suite', action='append', default=[], help='Run only suites whose name contains this word. Repeatable.')
    parser.add_argument('--report-dir', type=Path, default=BUILD / 'suite-results')
    args = parser.parse_args()
    args.report_dir.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=BUILD) as folder:
        work = Path(folder)
        saves = work / 'saves'
        saves.mkdir()
        if args.suite:
            (saves / 'nova-test-filter.txt').write_text('\n'.join(args.suite) + '\n')
        # The harness gives up by itself after 3600 steps.
        with (args.report_dir / 'game.log').open('w') as log:
            result = subprocess.run([*DISPLAY, args.runner, '--gles', '--fast', '--seed', '7', '--frames', '6000', '--save-dir', saves.as_posix(),
                                     game(work / 'game', args.game)], stdout=log, stderr=subprocess.STDOUT, timeout=1500,
                                    env={**os.environ, 'SDL_AUDIODRIVER': 'dummy'})
        report = saves / 'nova-test-report.json'
        report = json.loads(report.read_text()) if report.is_file() else {}
    (args.report_dir / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    (args.report_dir / 'junit.xml').write_text(junit(report) + '\n')
    lines, passed = summarize(report)
    print('\n'.join(lines))
    if result.returncode or not report.get('complete') or not passed:
        raise SystemExit(f'The suite failed. See {args.report_dir / "game.log"}')


if __name__ == '__main__':
    main()
