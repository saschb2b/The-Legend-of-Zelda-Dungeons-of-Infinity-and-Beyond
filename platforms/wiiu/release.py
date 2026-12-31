"""Check the exact SD card layout, the loader's menu and the executable inside a Wii U download."""
import stat
import struct
import zlib
from zipfile import ZipFile

ASSET = 'Dungeons-of-Infinity-and-Beyond-WiiU.zip'
TITLE = 'Dungeons of Infinity and Beyond'
FOLDER = 'wiiu/apps/dungeons-of-infinity-and-beyond/'
LIMIT = 128 << 20


def require(good, reason):
    if not good:
        raise ValueError(f'Wii U download: {reason}')


def part(data, at, size):
    require(at + size <= len(data), 'truncated file')
    return data[at:at + size]


def unpack(data, size, mode=zlib.MAX_WBITS):
    require(size <= LIMIT, 'oversize section')
    decoder = zlib.decompressobj(mode)
    result = decoder.decompress(data, size + 1)
    require(decoder.eof and len(result) == size and not decoder.unused_data, 'damaged compressed data')
    return result


def wuhb(data):
    """Follow the directory and file links as written by devkitPro/wut-tools, src/wuhbtool/services/RomFSStructs.h."""
    empty = 0xffffffff
    magic, size, end, _, dirs, ndirs, _, _, files, nfiles, base = struct.unpack_from('>4sI9Q', data)
    require((magic, size, base) == (b'WUHB', 80, 512) and base < end <= dirs and dirs + ndirs <= files and files + nfiles == len(data),
            'bad WUHB header')
    directory, table = part(data, dirs, ndirs), part(data, files, nfiles)
    parent, sibling, here, first, _, length = struct.unpack_from('>6I', directory)
    require((parent, sibling, first, length) == (0, empty, empty, 0), 'bad root directory')
    result = {}
    for folder, count in (('code', 1), ('meta', 2)):
        parent, following, child, entry, _, length = struct.unpack_from('>6I', directory, here)
        require(parent == 0 and child == empty and part(directory, here + 24, length) == folder.encode(), 'unexpected folder')
        for _ in range(count):
            parent, following_file, start, size, _, length = struct.unpack_from('>IIQQII', table, entry)
            name = folder + '/' + part(table, entry + 32, length).decode('ascii')
            require(parent == here and name not in result and 0 < size <= end - base - start, 'bad file entry')
            result[name] = part(data, base + start, size)
            entry = following_file
        require(entry == empty, 'unexpected file')
        here = following
    require(here == empty and result.keys() == {'code/root.rpx', 'meta/meta.ini', 'meta/iconTex.tga.gz'}, 'unexpected WUHB contents')
    return result


def check_rpx(data, version):
    """Check Cafe ELF32, the entry point, RPX flag and each uncompressed section against the executable's own CRC table."""
    require(data[:9] == b'\x7fELF\x01\x02\x01\xca\xfe' and struct.unpack_from('>HH', data, 16) == (0xfe01, 20), 'expected Wii U PowerPC')
    entry, _, table = struct.unpack_from('>III', data, 24)
    stride, count = struct.unpack_from('>HH', data, 46)
    require(stride == 40 and 0 < count <= 1024, 'bad section table')
    checksums = bytearray()
    crcs, info = b'', b''
    code = False
    # The executable must contain the game it claims to be. A desktop ELF or a menu-only RPX is not enough.
    imports = (b'VPADRead', b'VPADGetTPCalibratedPoint', b'GX2DrawEx', b'GX2CopyColorBufferToScanBuffer', b'AXSetVoiceDeviceMix',
               b'OSSwitchFiber', b'ProcUIProcessMessages', b'ProcUIDrawDoneRelease', b'SYSLaunchMenu', b'FSAFlushFile', b'FSARename')
    expected = {name + b'\0' for name in imports}
    expected.update((b'additions.txt', b'NovaMenu_', version.encode() + b'\0'))
    for index in range(count):
        kind, flags, address, at, size = struct.unpack_from('>5I', data, table + index * stride + 4)
        section = b'' if kind == 8 else part(data, at, size)  # SHT_NOBITS
        if flags & 0x08000000:
            section = unpack(section[4:], struct.unpack_from('>I', section)[0])
        if kind == 0x80000003:
            crcs, section = section, b''
        if kind == 0x80000004:
            info = section
        if flags & 4 and address <= entry < address + len(section):
            code = True
        checksums.extend(struct.pack('>I', zlib.crc32(section)))
        expected = {word for word in expected if word not in section}
    require(code and len(info) >= 56 and struct.unpack_from('>I', info, 52)[0] & 2, 'missing executable entry or RPX flag')
    require(checksums == crcs, 'RPX section checksum mismatch')
    require(not expected, f'missing game or platform data {sorted(expected)}')


def check(path, version):
    with ZipFile(path) as archive:
        names = {FOLDER + name for name in ('beyond.wuhb', 'README.txt', 'LICENSE.txt')}
        require(len(archive.infolist()) == len(names) and set(archive.namelist()) == names, 'unexpected SD layout')
        require(all(0 < item.file_size <= LIMIT and stat.S_ISREG(item.external_attr >> 16) for item in archive.infolist()), 'unexpected file type or size')
        require(b'GNU GENERAL PUBLIC LICENSE' in archive.read(FOLDER + 'LICENSE.txt'), 'missing license')
        require(b'zeldadoi.zip' in archive.read(FOLDER + 'README.txt'), 'missing setup instructions')
        files = wuhb(archive.read(FOLDER + 'beyond.wuhb'))
    menu = f'[menu]\nlongname={TITLE} {version}\nshortname={TITLE}\nauthor=Dungeons of Infinity\n'
    require(files['meta/meta.ini'] == menu.encode(), 'wrong title or version')
    icon = unpack(files['meta/iconTex.tga.gz'], 18 + 128 * 128 * 4 + 26, zlib.MAX_WBITS + 16)
    require(struct.unpack_from('<HHB', icon, 12) == (128, 128, 32), 'wrong icon')
    check_rpx(files['code/root.rpx'], version)
