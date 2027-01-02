"""상허니 (2027-01-02 07:31 "미니맵모드에서 회전과 회전교차로 방향 표시가 잘 안되. 교차로 진입에서 끝나더라구"): round it and out of it on the mini map; 07:28, 07:35: too fast, the arrow."""
import ctypes, math, struct, subprocess, tempfile, unittest
from pathlib import Path
import sys; sys.path.insert(0, str(Path(__file__).resolve().parent))
from test_v43_minimap import SRC, U
R = Path(__file__).resolve().parents[1]
MORE = 'extern "C" int want(int a, int e) { return minimap::roundabout(a, e); }\n'


def world(path):
    """a ring of 20 m round (0, 0), four roads of 400 m to it"""
    lon, lat = int(127.4 * U), int(36.35 * U); kx = 111320 * math.cos(math.radians(36.35)) / U; ky = 110950 / U; T = {}
    at = lambda e, n: (lon + round(e / kx), lat + round(n / ky))
    def link(p, c, w):
        for key, z, o in {(p[-1][1] >> 11, p[-1][0] >> 11): (p[::-1], (0, 2, 1)[w]), (p[0][1] >> 11, p[0][0] >> 11): (p, w)}.items() and [(k, *v) for k, v in {(p[-1][1] >> 11, p[-1][0] >> 11): (p[::-1], (0, 2, 1)[w]), (p[0][1] >> 11, p[0][0] >> 11): (p, w)}.items()]:
            T.setdefault(key, []).append(struct.pack('<I', z[0][0] - (key[1] << 11) | z[0][1] - (key[0] << 11) << 11 | c << 22 | o << 25 | len(z) - 1 << 27) + b''.join(struct.pack('bb', b[0] - a[0], b[1] - a[1]) for a, b in zip(z, z[1:])))
    on = lambda d: at(20 * math.sin(math.radians(d)), 20 * math.cos(math.radians(d)))
    for q in range(4):
        a = q * 90; link([on(a - k * 15) for k in range(7)], 5, 1)                 # against the clock
        u, v = math.sin(math.radians(a)), math.cos(math.radians(a)); link([on(a)] + [at((20 + k * 40) * u, (20 + k * 40) * v) for k in range(1, 10)], 1, 0)
    keys = sorted(T); b = struct.pack('<IIII', 0x32444b52, 1, 0, 24) + struct.pack('<II', 0xffffffff, 24); o = len(b) + 8 + 8 * (len(keys) + 1); idx = b''; body = b''
    for y, x in keys: idx += struct.pack('<II', y << 16 | x, o + len(body)); body += b''.join(T[(y, x)])
    Path(path).write_bytes(b + b'STR2' + struct.pack('<I', len(keys)) + idx + struct.pack('<II', 0xffffffff, o + len(body)) + body)
    return lambda e, n: (int((lon * kx + e) / kx / U * 9216000), int((lat * ky + n) / ky / U * 9216000))


class T(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.d = tempfile.mkdtemp(); (Path(cls.d) / 'm.cpp').write_text(SRC + MORE)
        subprocess.run(['clang++', '-O1', '-w', '-std=c++17', '-shared', '-fPIC', '-I', str(R), '-o', cls.d + '/m.so', cls.d + '/m.cpp'], check=True); cls.w = staticmethod(world(cls.d + '/s.bin'))
    def out(self, angle, exit_):                                                    # north towards it; where the line ends, seen 100 m before
        L = ctypes.CDLL(self.d + '/m.so'); self.assertEqual(L.init((self.d + '/s.bin').encode()), 1); o = (ctypes.c_int * 8)(); w = L.want(angle, exit_)
        for t in range(110):
            y = -330 + t * 2
            if t % 2 == 0: L.fix(*self.w(1, y), 100000 + t * 200)
            r = L.step(1, w, -20 - y, 0, -1, 3000, 0, 0, 1, 1000, 100000 + t * 200, o)
        self.assertEqual((r, o[3]), (2, 1)); return o[4] / 10, o[5] / 10 + y
    def test_right(self): e, n = self.out(90, 1); self.assertGreater(e, 60); self.assertLess(abs(n), 15)
    def test_straight_on(self): e, n = self.out(0, 2); self.assertGreater(n, 60); self.assertLess(abs(e), 15)
    def test_left(self): e, n = self.out(-90, 3); self.assertLess(e, -60); self.assertLess(abs(n), 15)
    def test_back(self): e, n = self.out(180, 4); self.assertLess(n, -50); self.assertLess(abs(e), 15)
    def test_by_the_number_alone(self): e, n = self.out(0, 3); self.assertLess(e, -60)
    def test_by_the_angle_alone(self): e, n = self.out(-90, 0); self.assertLess(e, -60)

    def test_too_fast(self):                                                       # from red to white and back, softly
        src = '#include <stdint.h>\n#include <stdio.h>\ntypedef uint32_t u32;\n'; s = (R / 'src/pipdraw.h').read_text(); i = s.index('inline int overPulse('); src += s[i:s.index('\n}\n', i) + 3]
        (Path(self.d) / 'p.cpp').write_text(src + 'int main() { for (u32 t = 0; t <= 2400; t += 10) printf("%d ", overPulse(t)); }'); subprocess.run(['clang++', '-o', self.d + '/p', self.d + '/p.cpp'], check=True)
        v = [int(x) for x in subprocess.run([self.d + '/p'], capture_output=True, text=True).stdout.split()]
        self.assertEqual((v[0], v[60], v[120], max(v), min(v)), (256, 0, 256, 256, 0)); self.assertLessEqual(max(abs(a - b) for a, b in zip(v, v[1:])), 10)



if __name__ == '__main__': unittest.main()
