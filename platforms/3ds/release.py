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
FOLDER = '3ds/beyond/'
PROGRAM = FOLDER + 'beyond.3dsx'
PACK = FOLDER + 'beyond.pack'
MANIFEST = 'manifest.json'
CONTENTS = {PROGRAM, PACK, 'README.txt', 'LICENSE.txt'}
TITLE = 'Dungeons of Infinity and Beyond'
HEADER = struct.Struct('<4sHH9I')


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


def additions(data):
    with ZipFile(io.BytesIO(data)) as pack:
        names = set(pack.namelist())
        required = {'additions.txt', 'base/sprites.txt', 'levels/data/data_d', 'levels/data/data_r'}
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
