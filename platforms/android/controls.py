"""Bake the web player's exact controls into one transparent texture for native SDL."""
import shutil
import subprocess
from pathlib import Path

from platforms.web.build import copy_controls

HERE = Path(__file__).parent


def atlas(work):
    copy_controls(work)
    shutil.copyfile(HERE / 'controls.html', work / 'controls.html')
    png = work / 'controls.png'
    subprocess.run(['google-chrome', '--headless', '--disable-gpu', '--hide-scrollbars',
                    '--default-background-color=00000000', '--window-size=2048,1024',
                    '--force-device-scale-factor=1', '--virtual-time-budget=500',
                    f'--user-data-dir={work / "chrome"}', f'--screenshot={png}',
                    (work / 'controls.html').resolve().as_uri()], check=True, timeout=45)
    data = png.read_bytes()
    if data[16:26] != bytes.fromhex('00000800000004000806') or len(data) < 30000:
        raise ValueError('Missing or invalid Android control atlas')
    return data


def write(source, work):
    data = atlas(work)
    (source / 'src/platform/sdl/Controls.h').write_text('static const unsigned char controlsPng[] = {\n' +
        ',\n'.join(','.join(map(str, data[i:i+32])) for i in range(0, len(data), 32)) + '\n};\n')
