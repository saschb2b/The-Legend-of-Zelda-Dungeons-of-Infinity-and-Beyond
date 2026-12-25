#!/usr/bin/env python3
"""Puts the website together in .build/site: the pages of web/, and the game for the browser in play/ and beta/.

  python3 platforms/site.py VERSION GAME BETA

VERSION is the one that the home page names. GAME is what platforms/build.py web has made of it, BETA what web-beta has. A page of web/play
stays where it is, beside the game.
"""
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def stage(site, version, game, beta):
    shutil.rmtree(site, ignore_errors=True)
    shutil.copytree(ROOT / 'web', site)
    home = site / 'index.html'
    home.write_text(home.read_text().replace('@@VERSION@@', version))
    shutil.copytree(game, site / 'play', dirs_exist_ok=True)
    shutil.copytree(beta, site / 'beta')


if __name__ == '__main__':
    if len(sys.argv) != 4:
        raise SystemExit(__doc__)
    stage(ROOT / '.build/site', *sys.argv[1:])
