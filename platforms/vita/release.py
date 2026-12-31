"""What may go into a Vita download. The release workflow reads this file on its own."""
import hashlib
import json
import re
import struct
import xml.etree.ElementTree as ET
from pathlib import Path
from zipfile import ZipFile

ASSET = 'Dungeons-of-Infinity-and-Beyond-Vita.vpk'
TITLE = 'Dungeons of Infinity and Beyond'
TITLE_ID = 'DOIB00001'
CONTENT_ID = f'HB0001-{TITLE_ID}_00-0000000000000000'
AREA = 'sce_sys/livearea/contents/'
PICTURES = {'sce_sys/icon0.png': (128, 128), AREA + 'bg0.png': (840, 500), AREA + 'startup.png': (280, 158)}
FILES = {'eboot.bin', 'sce_sys/param.sfo', *PICTURES, AREA + 'template.xml', 'LICENSE.txt', 'beyond.json'}


def app_version(version):
    """The bubble has room for two pairs of digits. The program and its manifest keep the whole version."""
    parts = re.fullmatch(r'(\d{1,2})\.(\d{1,2})\.\d+(?:-(?:beta|rc)\.\d+)?', version)
    if not parts:
        raise ValueError(f'The Vita cannot show the version {version!r}.')
    return '.'.join(n.zfill(2) for n in parts.groups())


def parameters(data):
    magic, revision, names, values, count = struct.unpack_from('<4s4I', data)
    if magic != b'\0PSF' or revision != 0x101 or not 20 + count * 16 <= names < values < len(data):
        raise ValueError('Damaged param.sfo.')
    found = {}
    for i in range(count):
        key, kind, size, room, offset = struct.unpack_from('<HHIII', data, 20 + i * 16)
        name = data[names + key:data.index(0, names + key, values)].decode('ascii')
        start = values + offset
        if name in found or size > room or start + size > len(data):
            raise ValueError('Damaged Vita parameter ' + name)
        value = data[start:start + size]
        found[name] = value.rstrip(b'\0').decode() if kind == 0x204 else value
    return found


def executable(data, version):
    """Inspect both VitaSDK's safe SELF and the ARM program it wraps. The VPK compresses the whole file."""
    if len(data) < 4096 or data[:4] != b'SCE\0':
        raise ValueError('Missing Vita SELF header.')
    header, size, total, _, kind, app, elf = struct.unpack_from('<7Q', data, 16)
    if not (kind == 4 and 0 < header < len(data) == total == header + size and 128 <= app <= header - 32 and app + 32 <= elf <= header - 52
            and struct.unpack_from('<Q', data, app)[0] == 0x2f00000000000002):
        raise ValueError('Expected a safe application from vita-make-fself -s.')
    if data[elf:elf + 7] != b'\x7fELF\x01\x01\x01' or struct.unpack_from('<HH', data, elf + 16) != (0xfe04, 40):
        raise ValueError('Expected a 32-bit little-endian ARM Vita application.')
    for part in (version.encode() + b'\0', b'VITA gxm', b'ux0:data/dungeons-of-infinity-and-beyond', b'setup/scene.png', b'base/rooms.txt'):
        if data.find(part, header) < 0:
            raise ValueError(f'Missing {part!r} in the Vita program.')


def check(path: Path, version: str):
    with ZipFile(path) as archive:
        entries = archive.infolist()
        if len(entries) != len(FILES) or set(archive.namelist()) != FILES:
            raise ValueError('Unexpected files in the Vita download.')
        for entry in entries:
            limit = (128 if entry.filename == 'eboot.bin' else 2) << 20
            if (entry.external_attr >> 28) not in (0, 8) or not 0 < entry.file_size <= limit:
                raise ValueError('Unexpected Vita file ' + entry.filename)
        contents = {entry.filename: archive.read(entry) for entry in entries}  # also checks CRCs
    manifest = json.loads(contents.pop('beyond.json'))
    sums = {name: hashlib.sha256(data).hexdigest() for name, data in contents.items()}
    if manifest.get('version') != version or manifest.get('sha256') != sums:
        raise ValueError('The Vita version or contents differ from the manifest.')
    sfo = parameters(contents['sce_sys/param.sfo'])
    expected = {'TITLE': TITLE, 'TITLE_ID': TITLE_ID, 'CONTENT_ID': CONTENT_ID, 'APP_VER': app_version(version), 'CATEGORY': 'gd'}
    if not expected.items() <= sfo.items():
        raise ValueError('Wrong Vita title or version.')
    executable(contents['eboot.bin'], version)
    for name, size in PICTURES.items():
        data = contents[name]
        if data[:16] != b'\x89PNG\r\n\x1a\n\0\0\0\rIHDR' or struct.unpack_from('>2I2B', data, 16) != (*size, 8, 3) or not data.endswith(b'IEND\xaeB\x60\x82'):
            raise ValueError('Wrong Vita picture ' + name)
    page = ET.fromstring(contents[AREA + 'template.xml'])
    if page.tag != 'livearea' or page.findtext('livearea-background/image') != 'bg0.png' or page.findtext('gate/startup-image') != 'startup.png':
        raise ValueError('The LiveArea cannot open its pictures.')
