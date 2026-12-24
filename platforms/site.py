#!/usr/bin/env python3
"""Puts the website together in .build/site: the home page from web/, and the game for the browser in play/.

  python3 platforms/site.py VERSION PAGE OLD

VERSION is the newest release, which the home page names. PAGE is what platforms/build.py web has made of it, dist/web. OLD is the website
that version 2.2.4 had. Its page for the Switch goes on, because the new engine does not run there yet.
"""
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def stage(site, version, page, old):
    shutil.rmtree(site, ignore_errors=True)
    shutil.copytree(ROOT / 'web', site, ignore=shutil.ignore_patterns('play'))
    keep_switch(site / 'play', old)
    shutil.copytree(page, site / 'play', dirs_exist_ok=True)
    home = site / 'index.html'
    home.write_text(home.read_text().replace('@@VERSION@@', version))


def keep_switch(play, old):
    """The page that makes the download for the Switch becomes switch.html, and play/?download=switch leads there. What it loads keeps its
    address. Only its looks came from the home page, which has others now, so they lie in switch/. The old player for the browser goes."""
    shutil.copytree(old / 'play', play, ignore=shutil.ignore_patterns('player*'))
    shutil.copytree(old / 'fonts', play / 'switch/fonts')
    text = (old / 'play/index.html').read_text()
    for name in ('../site.css', '../key.svg', '../entrance.png', 'licenses.txt'):
        shutil.copy(old / 'play' / name, play / 'switch')
        text = text.replace(f'"{name}"', f'"switch/{Path(name).name}"')
    (play / 'switch.html').write_text(text)


if __name__ == '__main__':
    if len(sys.argv) != 4:
        raise SystemExit(__doc__)
    stage(ROOT / '.build/site', sys.argv[1], Path(sys.argv[2]), Path(sys.argv[3]))
