"""Write the block format of script/packed.cpp on the build host, including for cross builds."""
import struct
import zlib

FORM = 3  # kPackedForm
BLOCK = 65536


def size(n):
    if n < 128:
        return bytes([n])
    return bytes([128 | (n & 127)]) + size(n >> 7)


def text(s):
    data = s.encode()
    return size(len(data)) + data


def number(n):
    if isinstance(n, bool):
        return b'\x02' if n else b'\x01'
    if isinstance(n, int):
        if 0 <= n <= 246:
            return bytes([9 + n])
        if -32768 <= n <= 32767:
            return b'\x03' + struct.pack('<h', n)
        if -2147483648 <= n <= 2147483647:
            return b'\x04' + struct.pack('<i', n)
    return b'\x05' + struct.pack('<d', n)


def pack(value):
    texts, shapes = {}, {}

    def encode(v):
        if isinstance(v, str):
            return b'\x06' + size(texts.setdefault(v, len(texts)))
        if isinstance(v, list):
            tag = b'\x07' + size(len(v))
            data = b''.join(map(encode, v))
        elif isinstance(v, dict):
            tag = b'\x08' + size(shapes.setdefault(tuple(v), len(shapes)))
            data = b''.join(map(encode, v.values()))
        else:
            return number(v)
        return tag + size(len(data)) + data

    data = encode(value)
    blocks = [zlib.compress(data[i:i + BLOCK]) for i in range(0, len(data), BLOCK)]
    head = size(len(texts)) + b''.join(map(text, texts)) + size(len(shapes))
    head += b''.join(size(len(fields)) + b''.join(map(text, fields)) for fields in shapes)
    head = zlib.compress(head + size(len(data)) + b''.join(size(len(block)) for block in blocks))
    body = size(len(head)) + head + b''.join(blocks)
    return struct.pack('<BI', FORM, zlib.crc32(body)) + body
