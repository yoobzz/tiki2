import struct, sys, glob, os
from collections import Counter
for f in sorted(glob.glob(sys.argv[1] + '/*.stl')):
    d = open(f, 'rb').read(); n = struct.unpack('<I', d[80:84])[0]
    idx = {}; tris = []
    for i in range(n):
        o = 84 + i * 50
        v = struct.unpack('<9f', d[o + 12:o + 48])
        t = []
        for k in range(3):
            key = tuple(round(c, int(os.environ.get("R","4"))) for c in v[3*k:3*k+3])
            t.append(idx.setdefault(key, len(idx)))
        tris.append(t)
    e = Counter()
    for a, b, c in tris:
        for p, q in ((a, b), (b, c), (c, a)): e[(p, q)] += 1
    zle = sum(1 for (p, q), c in e.items() if c != 1 or e.get((q, p), 0) != 1)
    deg = sum(1 for a, b, c in tris if a == b or b == c or a == c)
    V, F = len(idx), len(tris); E = len(e) // 2
    print(f"{os.path.basename(f):24s} trójkątów {F:6d}  złe krawędzie {zle:3d}  zdegenerowane {deg:3d}  Euler V-E+F={V-E+F}")
