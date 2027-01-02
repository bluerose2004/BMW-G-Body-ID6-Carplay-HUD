"""상허니 (2027-01-02 15:51 "신호대기로 정차하니 미니맵이 유턴 표시로 바뀌었음"): a left turn off a road of two carriageways is not drawn as a turn about."""
import ctypes, math, struct, subprocess, sys, tempfile, unittest
from pathlib import Path
R = Path(__file__).resolve().parents[1]; sys.path.insert(0, str(Path(__file__).resolve().parent)); import test_v43_minimap as M
U = 131072


def world(path, links):
    """links: ((x, y), (x, y), class, one way) in metres round 127.4 / 36.35"""
    lon, lat = int(127.4 * U), int(36.35 * U); kx = 111320 * math.cos(math.radians(36.35)) / U; ky = 110950 / U; T = {}
    for a, b, c, w in links:
        a, b = [(lon + round(p[0] / kx), lat + round(p[1] / ky)) for p in (a, b)]; n = max(1, math.ceil(max(abs(a[0] - b[0]), abs(a[1] - b[1])) / 120))
        p = [(a[0] + (b[0] - a[0]) * k // n, a[1] + (b[1] - a[1]) * k // n) for k in range(n + 1)]
        for key, (z, o) in {(b[1] >> 11, b[0] >> 11): (p[::-1], (0, 2, 1)[w]), (a[1] >> 11, a[0] >> 11): (p, w)}.items():
            T.setdefault(key, []).append(struct.pack('<I', z[0][0] - (key[1] << 11) | z[0][1] - (key[0] << 11) << 11 | c << 22 | o << 25 | n << 27) + b''.join(struct.pack('bb', r[0] - q[0], r[1] - q[1]) for q, r in zip(z, z[1:])))
    b = struct.pack('<IIII', 0x32444b52, 1, 0, 24) + struct.pack('<II', 0xffffffff, 24); keys = sorted(T); o = len(b) + 8 + 8 * (len(keys) + 1); idx = b''; body = b''
    for y, x in keys: idx += struct.pack('<II', y << 16 | x, o + len(body)); body += b''.join(T[(y, x)])
    Path(path).write_bytes(b + b'STR2' + struct.pack('<I', len(keys)) + idx + struct.pack('<II', 0xffffffff, o + len(body)) + body)
    return lambda e, n: (int((lon * kx + e) / kx / U * 9216000), int((lat * ky + n) / ky / U * 9216000))


class T(unittest.TestCase):
    def test_left_over_two_carriageways(self):
        with tempfile.TemporaryDirectory() as d:
            (Path(d) / 'm.cpp').write_text(M.SRC); subprocess.run(['clang++', '-O1', '-w', '-std=c++17', '-shared', '-fPIC', '-I', str(R), '-o', d + '/m.so', d + '/m.cpp'], check=True)
            for bend in (0, 35, 60):                                   # the street left: square to it, or leaving half right of that (five ways)
                k = math.radians(bend); far = (-16 - 300 * math.cos(k), 300 * math.sin(k))
                w = world(d + '/s.bin', [((0, -500), (0, 0), 0, 1), ((0, 0), (0, 400), 0, 1), ((-16, 400), (-16, 0), 0, 1), ((-16, 0), (-16, -500), 0, 1), ((0, 0), (-16, 0), 1, 0), ((-16, 0), far, 1, 0), ((0, 0), (300, 0), 1, 0)])
                L = ctypes.CDLL(d + '/m.so'); self.assertEqual(L.init((d + '/s.bin').encode()), 1); o = (ctypes.c_int * 8)(); n = 0
                for t in range(340):                                   # 10 m/s north, then 40 s at a red light 25 m before the crossing
                    y = min(-300 + t * 2, -25)
                    if t % 2 == 0: L.fix(*w(-2 + (t % 7) * .8 * (y == -25), y + (t % 5) * (y == -25)), 100000 + t * 200)
                    r = L.step(1, -90, int(-y), 0, -1, 3000, 0, 1, 1, 1000 if y < -25 else 0, 100000 + t * 200, o)
                    if r == 2: n += 1; self.assertGreater(o[5] / 10, -y - 30, (bend, t))      # the way ends in the street to the left, not back beside the car
                self.assertGreater(n, 150)


if __name__ == '__main__': unittest.main()
