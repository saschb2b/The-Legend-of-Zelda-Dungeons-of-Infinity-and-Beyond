"""Bake the web player's exact controls into one transparent texture for native SDL."""
import shutil
import subprocess
from pathlib import Path

from platforms.build_runner import edit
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


def apply(source):
    host = source / 'src/platform/sdl'
    data = atlas(source.parent)
    (host / 'Controls.h').write_text('static const unsigned char controlsPng[] = {\n' +
        ',\n'.join(','.join(map(str, data[i:i+32])) for i in range(0, len(data), 32)) + '\n};\n')
    header = host / 'Host.h'
    anchor = '    bool down[GP_BUTTON_COUNT] = {};'
    edit(header, anchor, anchor + '''
    uint32_t controlsTexture = 0;
    uint32_t changed[GP_BUTTON_COUNT] = {};
    bool animated[GP_BUTTON_COUNT] = {};''')
    pad = host / 'TouchPad.cpp'
    edit(pad, '#include <cmath>', '''#include <cmath>
#include "render/Renderer.h"
#include "util/Stb.h"
#include "Controls.h"''')
    # Preserve the runner's multi-touch capture, slide handling and button bindings.
    code = pad.read_text()
    layout = code.index('    double s = std::min(w, h), m = 0.05 * s;')
    end = code.index('    if (!shown) return all;', layout)
    edit(pad, code[layout:end], (HERE / 'layout.inc').read_text())
    edit(pad, 'double dist = std::hypot(x - cs[i].x, y - cs[i].y);', '''double dx = std::abs(x - cs[i].x);
        if (cs[i].button == GP_SELECT || cs[i].button == GP_START || cs[i].button == GP_STICKR)
            dx = std::max(0.0, dx - cs[i].r);
        double dist = std::hypot(dx, y - cs[i].y);''')
    edit(pad, '            down[b] = want[b];', '''            changed[b] = SDL_GetTicks();
            animated[b] = true;
            down[b] = want[b];''')
    edit(pad, '            down[b] = false;', '            animated[b] = false;\n            down[b] = false;')
    start = code.index('void TouchPad::draw(')
    end = code.index('}  // namespace gm::host', start)
    edit(pad, code[start:end], (HERE / 'draw.inc').read_text())
    menu = host / 'GameMenu.cpp'
    for condition in ('bool visible = ', 'bool buttonVisible = !open && '):
        edit(menu, condition + 'shortcut == FLOATING_BUTTON && (target().touchControls || input->touchPad.visible);',
             condition + 'shortcut == FLOATING_BUTTON && input->touchPad.visible;')
    edit(menu, '    cx = (inset[0] + w - inset[2]) / 2;',
         '    cx = (inset[0] + w - inset[2]) / 2 + 0.225 * s;')
    edit(menu, 'p.circle(cx, cy, rad, black, onButton ? 0.55 : 0.3);',
         'p.circle(cx, cy, rad, rgb(11, 33, 45), onButton ? 0.96 : 0.48);')
    edit(menu, 'bh, white, 0.7);', 'bh, rgb(255, 214, 130), onButton ? 1 : 0.55);')
