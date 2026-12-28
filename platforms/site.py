#!/usr/bin/env python3
"""Puts the website together in .build/site: the pages of web/, the game for the browser in play/, and in texts/ what translators need: a file for each
language as it is now, and new.po to begin another one with (docs/TRANSLATING.md).

  python3 platforms/site.py VERSION GAME [APP]

VERSION is the one that the home page names, and GAME is what platforms/build.py web has made of it. A page of web/play stays where it is, beside
the game. APP is the file for iPhone and iPad of the same version. With it altstore.json is there too, from which AltStore and SideStore install the
app and learn about new versions (https://faq.altstore.io/developers/make-a-source).
"""
import datetime
import html
import json
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT), str(ROOT / 'engine/tools')]
import translations  # noqa: E402
from platforms import build  # noqa: E402

RELEASES = 'https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases'
COLOUR = 'e0a93b'
SHOTS = ('village-deep', 'forest-deep', 'shot-temple', 'shot-shop', 'mines-deep')


def source(version, app, day):
    """The stores compare the app with this, so nothing here may differ from its Info.plist. Older ones read the newest version beside `versions`."""
    icon = build.HOME + 'play/icon-512.png'
    newest = {'version': version, 'buildVersion': str(build.one_number(version)), 'marketingVersion': version, 'date': day,
              'localizedDescription': f'What is new: {RELEASES}/tag/v{version}',
              'downloadURL': f'{RELEASES}/download/v{version}/{app.name}', 'size': app.stat().st_size, 'minOSVersion': build.OLDEST_IOS}
    return {
        'name': build.TITLE, 'identifier': build.PACKAGE + '.source', 'subtitle': 'A new dungeon every run', 'iconURL': icon, 'headerURL': build.HOME + 'media/share.jpg',
        'website': build.HOME, 'tintColor': COLOUR, 'featuredApps': [build.PACKAGE], 'news': [], 'apps': [{
            'name': build.TITLE, 'bundleIdentifier': build.PACKAGE, 'developerName': 'saschb2b', 'subtitle': 'A new dungeon every run', 'category': 'games',
            'localizedDescription': 'A fan-made roguelike with a new dungeon every run, drawn in HD-2D. The first start gets the original game by Justin Bohemier from PortMaster '
                                    '(46 MB), after that it needs no network. With buttons on the glass or a controller. Free and open source, and not affiliated with Nintendo.',
            'iconURL': icon, 'tintColor': COLOUR, 'screenshots': [{'imageURL': f'{build.HOME}media/{shot}.webp', 'width': 1280, 'height': 960} for shot in SHOTS],
            'versions': [newest], 'appPermissions': {'entitlements': [], 'privacy': {}},
            'version': version, 'versionDate': day, 'versionDescription': newest['localizedDescription'], 'downloadURL': newest['downloadURL'], 'size': newest['size']}]}


def stage(site, version, game, app=None):
    shutil.rmtree(site, ignore_errors=True)
    shutil.copytree(ROOT / 'web', site)
    home = site / 'index.html'
    home.write_text(home.read_text().replace('@@VERSION@@', version))
    shutil.copytree(game, site / 'play', dirs_exist_ok=True)
    shutil.copy(ROOT / 'platforms/licenses/online/EULA.txt', site / 'terms.txt')  # the game names this address before it plays over the internet for the first time
    languages = site / 'texts/index.html'
    links = [f'<a class="button" href="{code}.po" lang="{code}" download>{html.escape(name)}</a>' for code, name in translations.lay_out(languages.parent)]
    languages.write_text(languages.read_text(encoding='utf-8').replace('@@LANGUAGES@@', '\n    '.join(links)), encoding='utf-8')
    if app:
        now = datetime.datetime.now(datetime.timezone.utc).strftime('%Y-%m-%dT%H:%M:%SZ')
        (site / 'altstore.json').write_text(json.dumps(source(version, Path(app), now), indent=2) + '\n')


if __name__ == '__main__':
    if len(sys.argv) not in (3, 4):
        raise SystemExit(__doc__)
    stage(ROOT / '.build/site', *sys.argv[1:])
