"""Build the local browser runner from the engine. No game data is linked."""
import argparse
import base64
import json
import shutil
import subprocess
from pathlib import Path

from portable import verify_file
from platforms.build_runner import ENGINE

HERE = Path(__file__).resolve().parent


def copy_controls(folder):
    """Use the same touch controls in the local player and on Pages."""
    shutil.copyfile(HERE / 'touch.js', folder / 'touch.js')
    glyphs = HERE.parents[1] / 'assets/buttons'
    output = folder / 'buttons'
    output.mkdir(exist_ok=True)
    for name in ('LICENSE.txt', 'manifest.json'):
        shutil.copyfile(glyphs / name, output / name)
    # file:// pages cannot load other local files as CSS masks in Chrome.
    # Embed the original PNG bytes so the glyphs also paint on the first frame.
    css = (HERE / 'touch.css').read_text()
    for entry in json.loads((glyphs / 'manifest.json').read_text()):
        path = glyphs / entry['file']
        token = f'url(buttons/{path.name})'
        if token in css:
            verify_file(path, entry['sha256'])
            image = base64.b64encode(path.read_bytes()).decode('ascii')
            css = css.replace(token, f'url(data:image/png;base64,{image})')
    (folder / 'touch.css').write_text(css)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    output = parser.parse_args().output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    # Native WebAssembly exceptions avoid a JS round trip on the interpreter's
    # hot path. Older browsers need Asyncify and its compatible exception ABI.
    for name, jspi, exceptions in [('player-jspi', 'ON', '-fwasm-exceptions'), ('player', 'OFF', '-fexceptions')]:
        build = output / ('build-' + name)
        subprocess.run(['emcmake', 'cmake', '-S', ENGINE, '-B', build, '-DCMAKE_BUILD_TYPE=Release',
                        '-DBROWSER_JSPI=' + jspi, '-DCMAKE_CXX_FLAGS=' + exceptions], check=True)
        subprocess.run(['cmake', '--build', build, '--target', 'player', '-j4'], check=True)
        shutil.copyfile(build / 'player.js', output / (name + '.js'))
    shutil.copyfile(HERE / 'index.html', output / 'index.html')
    copy_controls(output)


if __name__ == '__main__':
    main()
