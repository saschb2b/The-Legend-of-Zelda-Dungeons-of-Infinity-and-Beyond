#!/usr/bin/env python3
"""Puts the website together in .build/site: the home page from web/, and the game for the browser in play/.

  python3 platforms/site.py VERSION [PAGE]

VERSION is the newest release, which the home page names. PAGE is what platforms/build.py web has made of it, dist/web if it is not given.
"""
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def stage(site, version, page):
    shutil.rmtree(site, ignore_errors=True)
    shutil.copytree(ROOT / 'web', site, ignore=shutil.ignore_patterns('play'))
    shutil.copytree(page, site / 'play')
    home = site / 'index.html'
    home.write_text(home.read_text().replace('@@VERSION@@', version))


if __name__ == '__main__':
    if len(sys.argv) not in (2, 3):
        raise SystemExit(__doc__)
    stage(ROOT / '.build/site', sys.argv[1], Path(sys.argv[2]) if len(sys.argv) > 2 else ROOT / 'dist/web')
