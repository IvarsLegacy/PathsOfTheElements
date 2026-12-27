"""Replaces the user and machine name in the header of compiled Papyrus scripts (.pex) by neutral ones.
    python -I tools/pex_clean.py <file.pex> [...]"""
import struct, sys

def clean(path):
    d = bytearray(open(path, 'rb').read())
    assert d[:4] == bytes.fromhex('FA57C0DE'), path
    pos = 4 + 2 + 2 + 8  # magic, version major/minor, game id, compile time (big endian)
    out = d[:pos]
    for i, repl in enumerate((None, b'user', b'pc')):  # source file name, user name, machine name
        n = struct.unpack('>H', d[pos:pos + 2])[0]
        s = bytes(d[pos + 2:pos + 2 + n]); pos += 2 + n
        if repl is not None: s = repl
        out += struct.pack('>H', len(s)) + s
    out += d[pos:]
    open(path, 'wb').write(out)
    print('cleaned', path)

for p in sys.argv[1:]: clean(p)
