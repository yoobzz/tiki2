import struct, sys, glob
for f in sys.argv[1:]:
    d = bytearray(open(f, 'rb').read()); n = struct.unpack('<I', d[80:84])[0]
    rep = {}
    for i in range(n):
        o = 84 + i * 50 + 12
        for k in range(3):
            v = struct.unpack('<3f', d[o + 12*k:o + 12*k + 12])
            key = tuple(round(c, 2) for c in v)
            w = rep.setdefault(key, v)
            d[o + 12*k:o + 12*k + 12] = struct.pack('<3f', *w)
    open(f, 'wb').write(d)
