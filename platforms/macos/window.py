#!/usr/bin/env python3
"""Writes the file `window` beside this one: how the Finder shows the disk with the app. platforms/build.py puts it there as .DS_Store.

  pip install ds_store
  python3 platforms/macos/window.py
"""
from pathlib import Path

from ds_store import DSStore

SIZE = 640, 440
PLACES = {'Dungeons of Infinity and Beyond.app': (180, 130), 'Applications': (460, 130), 'How to open it.txt': (180, 320), 'LICENSE.txt': (460, 320)}
ICONS = {
    'viewOptionsVersion': 1, 'arrangeBy': 'none', 'iconSize': 112.0, 'textSize': 13.0, 'labelOnBottom': True, 'showIconPreview': False, 'showItemInfo': False,
    'gridSpacing': 100.0, 'gridOffsetX': 0.0, 'gridOffsetY': 0.0, 'scrollPositionX': 0.0, 'scrollPositionY': 0.0,
    'backgroundType': 0, 'backgroundColorRed': 1.0, 'backgroundColorGreen': 1.0, 'backgroundColorBlue': 1.0}

if __name__ == '__main__':
    file = Path(__file__).with_name('window')
    file.unlink(missing_ok=True)
    with DSStore.open(str(file), 'w+') as store:
        bars = ('ShowToolbar', 'ShowTabView', 'ShowStatusBar', 'ShowPathbar', 'ShowSidebar', 'ContainerShowSidebar', 'PreviewPaneVisibility')
        store['.']['vSrn'] = 'long', 1
        store['.']['bwsp'] = {**dict.fromkeys(bars, False), 'SidebarWidth': 180, 'WindowBounds': '{{200, 200}, {%d, %d}}' % SIZE}
        store['.']['icvp'] = ICONS
        store['.']['icvl'] = 'type', b'icnv'
        for name, place in PLACES.items():
            store[name]['Iloc'] = place
