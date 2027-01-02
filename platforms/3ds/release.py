"""Verify the New Nintendo 3DS download without running it. Also used for a late attachment to a release."""

import hashlib
import io
import json
import re
import stat
import struct
from pathlib import Path
from zipfile import ZipFile

ASSET = 'Dungeons-of-Infinity-and-Beyond-3DS.zip'
CIA = 'Dungeons-of-Infinity-and-Beyond-3DS.cia'
TITLE_ID = 0x000400000D01B700
FOLDER = '3ds/beyond/'
PROGRAM = FOLDER + 'beyond.3dsx'
PACK = FOLDER + 'beyond.pack'
MANIFEST = 'manifest.json'
CONTENTS = {PROGRAM, PACK, 'README.txt', 'LICENSE.txt'}
TITLE = 'Dungeons of Infinity and Beyond'
HEADER = struct.Struct('<4sHH9I')


def title_version(version):
    """The HOME Menu has six bits each for major and minor, four for patch. The full label is in the icon."""
    major, minor, patch = map(int, version.partition('-')[0].split('.'))
    if not (0 <= major < 64 and 0 <= minor < 64 and 0 <= patch < 16):
        raise ValueError(f'Cannot represent {version} as a 3DS title version')
    return major << 10 | minor << 4 | patch


def check_cia(path, launcher, version):
    """One SD application with the same icon and additions as the validated Homebrew Launcher ZIP."""
    if not 0x3900 < path.stat().st_size <= 64 << 20:
        raise ValueError('Wrong CIA size')
    data = path.read_bytes()
    header, kind, fmt, certificates, ticket, tmd, meta, length = struct.unpack_from('<IHHIIIIQ', data)
    if (header, kind, fmt, certificates, ticket, tmd, meta) != (0x2020, 0, 0, 0xa00, 0x350, 0xb34, 0x3ac0) or data[32:header] != b'\x80' + bytes(8191):
        raise ValueError('Expected a single application in the CIA')
    # Each section begins on a 64-byte boundary. Ticket and title metadata use big-endian integers.
    def aligned(size):
        return (size + 63) & ~63

    start = aligned(header) + aligned(certificates)
    record = start + aligned(ticket)
    app = record + aligned(tmd)
    if length < 0xc00 or length % 512 or app + length + meta != len(data):
        raise ValueError('Incomplete CIA application')
    for offset, field, number in ((start, 0x1dc, 0x1e6), (record, 0x18c, 0x1dc)):
        if (struct.unpack_from('>Q', data, offset + field)[0] != TITLE_ID
                or struct.unpack_from('>H', data, offset + number)[0] != title_version(version)):
            raise ValueError('Wrong CIA title ID or version')
    content = data[app:app + length]
    if (struct.unpack_from('>H', data, record + 0x1de)[0] != 1
            or struct.unpack_from('>HHQ32s', data, record + 0xb08) != (0, 0, length, hashlib.sha256(content).digest())):
        raise ValueError('Wrong CIA content size or checksum')
    if (struct.unpack_from('<4sIQ', content, 0x100) != (b'NCCH', length // 512, TITLE_ID)
            or struct.unpack_from('<Q', content, 0x118)[0] != TITLE_ID or content[0x150:0x15a] != b'CTR-H-DOIB'
            or struct.unpack_from('<Q', content, 0x400)[0] != TITLE_ID):
        raise ValueError('Wrong HOME Menu application')
    # A launcher build inherits services. A HOME Menu installation needs them in its own extended header.
    dependencies = set(struct.unpack_from('<48Q', content, 0x240))
    services = {content[i:i + 8].rstrip(b'\0') for i in range(0x450, 0x550, 8)}
    if not {0x0004013000002e02, 0x0004013000002f02} <= dependencies or not {b'soc:U', b'ssl:C'} <= services:
        raise ValueError('Missing HOME Menu network services for first setup')
    sector, count = struct.unpack_from('<II', content, 0x1a0)
    if sector < 5 or not count or (sector + count) * 512 != length:
        raise ValueError('Wrong CIA executable extent')
    base = sector * 512
    files = {}
    for index in range(10):
        name, offset, size = struct.unpack_from('<8sII', content, base + 16 * index)
        name = name.rstrip(b'\0')
        if not name and not size:
            continue
        begin = base + 512 + offset
        block = content[begin:begin + size]
        end = base + 512 - 32 * index
        if not size or len(block) != size or name in files or hashlib.sha256(block).digest() != content[end - 32:end]:
            raise ValueError('Bad CIA executable file')
        files[name] = block
    if set(files) != {b'.code', b'icon', b'banner', b'logo'} or not files[b'banner'].startswith(b'CBMD'):
        raise ValueError('Missing HOME Menu program, icon or banner')
    with ZipFile(launcher) as archive:
        if files[b'icon'] != archive.read(PROGRAM)[-0x36c0:] or files[b'icon'] != data[-0x36c0:]:
            raise ValueError('CIA icon differs from the Homebrew Launcher')
        if archive.read(PACK) not in files[b'.code']:
            raise ValueError('CIA does not contain the matching beyond.pack')


def executable(data, version):
    """3dsxtool writes three segments, six relocation counts, their tables and the SMDH. No embedded RomFS."""
    if len(data) < HEADER.size + 24:
        raise ValueError('Short 3DSX header')
    magic, size, reloc, fmt, flags, code, ro, rw, bss, offset, length, romfs = HEADER.unpack_from(data)
    if (magic, size, reloc, fmt, flags, romfs) != (b'3DSX', HEADER.size, 8, 0, 0, 0):
        raise ValueError('Expected a 3DSX with metadata')
    counts = struct.unpack_from('<6I', data, size)
    end = size + 3 * reloc + code + ro + rw - bss + sum(counts) * 4
    if not code or not ro or not rw or bss > rw or not sum(counts) or end != offset or length != 0x36c0 or offset + length != len(data):
        raise ValueError('Incomplete 3DSX segments, relocations or metadata')
    smdh = data[offset:]
    if smdh[:4] != b'SMDH' or not any(smdh[-48 * 48 * 2:]):
        raise ValueError('Missing Homebrew Launcher icon')
    for start, expected in ((8, TITLE), (136, f'New Nintendo 3DS - {version}'), (392, 'Dungeons of Infinity')):
        if not smdh[start:].startswith((expected + '\0').encode('utf-16-le')):
            raise ValueError('Unexpected Homebrew Launcher title or version')
    return code, ro, rw, bss


def models():
    """Only the project's declared models, independent of what a download says it contains."""
    listing = Path(__file__).resolve().parents[2] / 'game' / 'additions.txt'
    return set(re.findall(r'^file (models/(?:palette\.json|[a-z0-9_-]+/[a-z0-9_-]+\.glb))$', listing.read_text(encoding='utf-8'), re.M))


def additions(data):
    with ZipFile(io.BytesIO(data)) as pack:
        names = set(pack.namelist())
        required = {'additions.txt', 'setup/scene.png', 'base/sprites.txt', 'levels/data/data_d', 'levels/data/data_r'}
        required.update(models())
        if not required <= names or len(pack.infolist()) != len(names):
            raise ValueError('Missing or repeated additions')
        for name in names - required:
            if not re.fullmatch(r'(?:(?:base|text)/[^/]+\.(?:po|txt)|(?:pictures|buttons)/[^/]+\.(?:png|txt)|shaders/[^/]+\.[fv]sh|'
                                r'sounds/(?:Sound_[^/]+|Music_ClawMachine)\.(?:wav|ogg)|letters/[^/]+/(?:pixels|world|heading|signs))', name):
                raise ValueError(f'Unexpected file in beyond.pack: {name}')
        if sum(entry.file_size for entry in pack.infolist()) > 128 << 20 or pack.testzip():
            raise ValueError('Damaged or oversized additions')


def check(path: Path, version: str):
    with ZipFile(path) as archive:
        entries = archive.infolist()
        if len(entries) != len(CONTENTS) + 1 or set(archive.namelist()) != CONTENTS | {MANIFEST}:
            raise ValueError('Unexpected files in the New 3DS package')
        if any(not stat.S_ISREG(entry.external_attr >> 16) or not 0 < entry.file_size <= 64 << 20 for entry in entries):
            raise ValueError('Expected regular files of the New 3DS package')
        record = json.loads(archive.read(MANIFEST))
        if (not isinstance(record, dict) or record.get('version') != version or record.get('target') != '3ds'
                or not re.fullmatch('[a-f0-9]{40}', str(record.get('commit'))) or not re.fullmatch('[a-f0-9]{8}', str(record.get('rules')))):
            raise ValueError('Wrong target, version, commit or rules')
        rules = path.with_name('rules.txt')
        if rules.exists() and rules.read_text().strip() != record['rules']:
            raise ValueError('The rules in the archive do not match the ones beside it')
        sums = {}
        for name in sorted(CONTENTS):
            data = archive.read(name)
            sums[name] = hashlib.sha256(data).hexdigest()
            if name == PROGRAM:
                executable(data, version)
            if name == PACK:
                additions(data)
        if record.get('sha256') != sums:
            raise ValueError('The files do not match the New 3DS manifest')
    return record
