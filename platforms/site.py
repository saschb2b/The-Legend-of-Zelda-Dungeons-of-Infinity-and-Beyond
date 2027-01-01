#!/usr/bin/env python3
"""Puts the website together in .build/site: the pages of web/, the game for the browser in play/, and in texts/ what translators need: a file for each
language as it is now, and new.po to begin another one with (docs/TRANSLATING.md).

  python3 platforms/site.py VERSION GAME [APP]

VERSION is the one that the home page names, and GAME is what platforms/build.py web has made of it. A page of web/play stays where it is, beside
the game. APP is the file for iPhone and iPad of the newest available version. With it altstore.json is there too, from which AltStore and SideStore install the
app and learn about new versions (https://faq.altstore.io/developers/make-a-source).
"""
import datetime
import html
import json
import os
import plistlib
import re
import shutil
import sys
from pathlib import Path
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT), str(ROOT / 'engine/tools')]
import translations  # noqa: E402
from platforms import build  # noqa: E402

RELEASES = 'https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases'
COLOUR = 'e0a93b'
SHOTS = ('village-deep', 'forest-deep', 'shot-temple', 'shot-shop', 'mines-deep')


def source(version, app, day):
    """The stores compare the app with this, so nothing here may differ from its Info.plist. Older ones read the newest version beside `versions`."""
    # The published release can be older than the pages.
    with ZipFile(app) as package:
        about = plistlib.loads(package.read(f'Payload/{build.TITLE}.app/Info.plist'))
    version = about.get('CFBundleShortVersionString', version)
    privacy = {key: value for key, value in about.items() if key.endswith('UsageDescription')}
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
            'versions': [newest], 'appPermissions': {'entitlements': [], 'privacy': privacy},
            'version': version, 'versionDate': day, 'versionDescription': newest['localizedDescription'], 'downloadURL': newest['downloadURL'], 'size': newest['size']}]}


def language_list(code, names):
    names = list(names)
    if code in ('ja', 'zh-Hans', 'zh-Hant'):
        return '、'.join(names)
    conjunction = {'en': 'and', 'fr': 'et', 'es': 'y', 'de': 'und', 'pt-BR': 'e', 'it': 'e', 'nl': 'en', 'pl': 'i', 'ru': 'и', 'tr': 've'}.get(code)
    if not conjunction or len(names) < 2:
        return ', '.join(names)
    return f"{', '.join(names[:-1])} {conjunction} {names[-1]}"


def homes(site, version):
    """The pages share the game and media at the root. Only the English page chooses a language."""
    pages = {file.name.split('.')[1]: json.loads(file.read_text(encoding='utf-8')) for file in sorted((ROOT / 'game/text').glob('site.*.json'))}
    for code, words in pages.items():
        missing = [key for key in pages['en'] if not words.get(key, '').strip()]
        if missing:
            if code == 'en':
                raise ValueError(f"site.en.json has empty texts at {', '.join(missing)}")
            print(f"site.{code}.json uses English for {', '.join(missing)}", file=sys.stderr)
            words.update({key: pages['en'][key] for key in missing})
    # Alphabetically by the name in each language, grouped by script.
    script = {'ru': 1, 'ja': 2, 'ko': 3, 'zh-Hans': 4, 'zh-Hant': 5}
    order = sorted(pages, key=lambda code: (script.get(code, 0), pages[code]['language'].casefold()))
    paths = {code: '' if code == 'en' else code + '/' for code in order}
    template = (ROOT / 'web/index.html').read_text(encoding='utf-8')
    detect = (ROOT / 'web/language.js').read_text(encoding='utf-8')
    alternatives = '\n  '.join(f'<link rel="alternate" hreflang="{code}" href="{build.HOME}{path}">' for code, path in {**paths, 'x-default': ''}.items())
    game = {'en': 'English', **{language.path.stem: language.field('X-Language-Name') for language in build.translations()}}
    for code, words in pages.items():
        root = '../' if paths[code] else ''
        links = []
        for other, path in paths.items():
            current = ' aria-current="page"' if other == code else ''
            name = html.escape(pages[other]['language'])
            links.append(f'<a lang="{other}" hreflang="{other}" href="{root + path or "./"}"{current}>{name}</a>')
        controls = {key.removeprefix('controls.'): value for key, value in words.items() if key.startswith('controls.')}
        values = {key: html.escape(value.replace('@@VERSION@@', version)) for key, value in words.items()}
        values['runs.languages'] = values['runs.languages'].replace('@@LANGUAGES@@', html.escape(language_list(code, game.values())))
        # Stars mark the word in gold in a caption, or the link in the note without JavaScript.
        for key in ('rain', 'water', 'fire', 'leaves', 'lava'):
            values[key] = re.sub(r'\*([^*]+)\*', r'<b>\1</b>', values[key])
        values['noscript'] = re.sub(r'\*([^*]+)\*', rf'<a href="{RELEASES}">\1</a>', values['noscript'])
        values.update(LANG=code, ROOT=root, VERSION=html.escape(version), MAC_VERSION=html.escape(os.environ.get("MAC_VERSION", version)), CANONICAL=build.HOME + paths[code], ALTERNATES=alternatives,
                      DETECT=f'<script data-languages="{" ".join(pages)}">\n{detect}</script>' if code == 'en' else '',
                      NOTICE='' if code in game else f'<p class="notice">{values["runs.not_yet"]}</p>',
                      SWITCH='\n        '.join(links), CONTROLS=json.dumps(controls, ensure_ascii=False).replace('<', r'\u003c'))
        for system in ('N3DS', 'CIA', 'VITA', 'WIIU'):
            key = system + '_VERSION'
            values[key] = html.escape(os.environ.get(key, '' if system == 'CIA' else version))
        home = site / paths[code] / 'index.html'
        home.parent.mkdir(parents=True, exist_ok=True)
        home.write_text(re.sub(r'@@([\w.]+)@@', lambda match: values[match[1]], template), encoding='utf-8')


def stage(site, version, game, app=None):
    shutil.rmtree(site, ignore_errors=True)
    shutil.copytree(ROOT / 'web', site)
    homes(site, version)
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
