#!/usr/bin/env python3
"""Puts the website together in .build/site: the home page, the game for the browser in play/, and its next version in beta/.

  python3 platforms/site.py OLD BETA [VERSION PAGE]

OLD is the website that version 2.2.4 had, BETA what platforms/build.py web-beta has made of the newest version of all. Until a release has
the new engine, that is all, and nothing changes for players. After that VERSION is the newest release, which the home page names, and PAGE
what platforms/build.py web has made of it. Of the old website only the page for the Switch goes on then, because the new engine does not
run there yet.
"""
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def stage(site, old, beta, version=None, page=None):
    shutil.rmtree(site, ignore_errors=True)
    if page:
        shutil.copytree(ROOT / 'web', site, ignore=shutil.ignore_patterns('play'))
        keep_switch(site / 'play', old)
        shutil.copytree(page, site / 'play', dirs_exist_ok=True)
        home = site / 'index.html'
        home.write_text(home.read_text().replace('@@VERSION@@', version))
    else:
        shutil.copytree(old, site)
    shutil.copytree(beta, site / 'beta')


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
    if len(sys.argv) not in (3, 5):
        raise SystemExit(__doc__)
    old, beta, *release = sys.argv[1:]
    stage(ROOT / '.build/site', Path(old), Path(beta), *release)
