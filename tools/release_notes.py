#!/usr/bin/env python3
"""release_notes.py v3.0.0-beta.1: the text of a release on GitHub, which is also what the game shows under Updates.

It is the page docs/releases/TAG.md without its first heading. Its pictures and links are relative, so that one can read it on every
branch. Here they get the addresses that they have at the tag. A version without a page gets its section of CHANGELOG.md."""
import re
import sys

from changelog import PLACE, ROOT, section

RAW = PLACE.replace('github.com', 'raw.githubusercontent.com')


def at_tag(text, tag):
    files = f'{PLACE}/blob/{tag}/'
    text = re.sub(r'(\]\(|href=")\.\./\.\./', rf'\g<1>{files}', text)
    text = re.sub(r'(\]\(|href=")\.\./([^)"]*\.md)', rf'\g<1>{files}docs/\g<2>', text)
    text = re.sub(r'(\]\(|href=")(?!https?:|#)([^)"/]*\.md)', rf'\g<1>{files}docs/releases/\g<2>', text)
    return re.sub(r'(\]\(|src="|href=")\.\./', rf'\g<1>{RAW}/{tag}/docs/', text)


def text_of(tag, root=ROOT):
    page = root / 'docs/releases' / f'{tag}.md'
    if page.exists():
        text = re.sub(r'\A# .*\n+', '', page.read_text(encoding='utf-8'))
        if 'TODO' in text:
            raise SystemExit(f'{page.name} still has a TODO in it')
        return at_tag(text, tag)
    text = section((root / 'CHANGELOG.md').read_text(encoding='utf-8'), tag.removeprefix('v'))
    if not text:
        raise SystemExit(f'{tag} has no page in docs/releases/ and no section in CHANGELOG.md')
    return text + '\n'


if __name__ == '__main__':
    if len(sys.argv) != 2 or not sys.argv[1].startswith('v'):
        raise SystemExit(__doc__)
    print(text_of(sys.argv[1]), end='')
