"""v4.3, 상허니 (2026-12-31 09:14, 10:33, 10:35): the mini map: the streets' file, the way found on it, the menu's rows, the third mode."""
import ctypes, re, struct, subprocess, tempfile, unittest
from pathlib import Path
R = Path(__file__).resolve().parents[1]
SRC = r'''
#include "src/minimap.h"
#include <unistd.h>
#include <fcntl.h>
static long rd(int f, void *p, unsigned long n) { return read(f, p, n); }
static long sk(int f, long o, int w) { return lseek(f, o, w); }
static minimap::Mini G;
extern "C" int init(const char *f) { roadkind::Io io = { open(f, 0), rd, sk }; return G.begin(io); }
extern "C" int see(int kmh) { G.range16 = 0; return G.see(kmh * 1000 / 36 + 1, 1); }
extern "C" int glide(int a, int b, int ms) { G.range16 = 0; G.see(a * 1000 / 36 + 1, 1000); int r = 0; for (int t = 200; t <= ms; t += 200) r = G.see(b * 1000 / 36 + 1, 1000 + t); return r; }
extern "C" void fix(int x, int y, unsigned t) { G.fix(x, y, t); }
extern "C" int step(int route, int want, int dist, int nw, int ns, int rem, int A, int T, int all, int cm, unsigned now, int *o) {
  minimap::Phone h = { !!route, want, dist, nw, ns, rem }; const minimap::Scene *a = G.step(h, A, T, all, cm, 0, now); if (!a) return -1;
  o[0] = a->car.x; o[1] = a->car.y; o[2] = a->head; o[3] = a->line; if (a->line) { const minimap::P e = a->v->at(a->v->end); o[4] = e.x - a->car.x; o[5] = e.y - a->car.y; o[6] = a->v->spot - a->s; } return a->kind; }
'''
U = 131072
def world(path, rk=True):
    """a grid of streets 100 m apart round 127.4 / 36.35, behind an empty file of road kinds"""
    import math
    lon, lat = int(127.4 * U), int(36.35 * U); kx = 111320 * math.cos(math.radians(36.35)) / U; ky = 110950 / U
    T = {}
    at = lambda i, j: (lon + round(i * 100 / kx), lat + round(j * 100 / ky))
    def link(a, b):
        n = 3; pts = [(a[0] + (b[0] - a[0]) * k // n, a[1] + (b[1] - a[1]) * k // n) for k in range(n + 1)]
        for key, z in {(b[1] >> 11, b[0] >> 11): pts[::-1], (a[1] >> 11, a[0] >> 11): pts}.items():
            T.setdefault(key, []).append(struct.pack('<I', z[0][0] - (key[1] << 11) | z[0][1] - (key[0] << 11) << 11 | 2 << 22 | n << 27) + b''.join(struct.pack('bb', q[0] - p[0], q[1] - p[1]) for p, q in zip(z, z[1:])))
    for i in range(-6, 7):
        for j in range(-6, 7):
            if i < 6: link(at(i, j), at(i + 1, j))
            if j < 6: link(at(i, j), at(i, j + 1))
    b = struct.pack('<IIII', 0x32444b52, 1, 0, 24) + struct.pack('<II', 0xffffffff, 24)
    if rk:
        keys = sorted(T); o = len(b) + 8 + 8 * (len(keys) + 1); idx = b''; body = b''
        for y, x in keys: idx += struct.pack('<II', y << 16 | x, o + len(body)); body += b''.join(T[(y, x)])
        b += b'STR2' + struct.pack('<I', len(keys)) + idx + struct.pack('<II', 0xffffffff, o + len(body)) + body
    Path(path).write_bytes(b); return lambda e, n: (int((lon * kx + e) / kx / U * 9216000), int((lat * ky + n) / ky / U * 9216000))

class MiniMap(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.d = tempfile.mkdtemp(); (Path(cls.d) / 'm.cpp').write_text(SRC)
        subprocess.run(['clang++', '-O1', '-w', '-std=c++17', '-shared', '-fPIC', '-I', str(R), '-o', cls.d + '/m.so', cls.d + '/m.cpp'], check=True); cls.w = staticmethod(world(cls.d + '/s.bin'))
    def drive(self, plan, secs=20, rows=(0, 0, 0)):
        L = ctypes.CDLL(self.d + '/m.so'); self.assertEqual(L.init((self.d + '/s.bin').encode()), 1); o = (ctypes.c_int * 8)(); out = []
        for t in range(secs * 5):                             # north at 10 m/s from (0, -220)
            y = -220 + t * 2
            if t % 2 == 0: L.fix(*self.w(3, y), 100000 + t * 200)
            r = L.step(*plan(y), *rows, 1000, 100000 + t * 200, o); out.append((y, r, list(o)))
        return out
    def test_the_destination_round_a_corner(self):
        # right at (0, 100), then 80 m on
        out = [x for x in self.drive(lambda y: (1, 90, max(100 - y, 0), 0, 80, 180 - y), rows=(1, 0, 0), secs=32) if x[1] == 3]
        self.assertGreater(len(out), 20); self.assertLessEqual(-120, out[0][0]); self.assertLess(out[0][0], -80)     # from 300 m before it on
        y, _, o = out[5]; self.assertLess(abs(o[4] - 800), 160); self.assertLess(abs(o[5] - (100 - y) * 10), 160); self.assertLess(abs(o[2]), 40)
    def test_it_stays_up_to_the_destination(self):   # 2026-12-31 17:56 "AR모드로 왔다 갔다 3번 정도 했어": TMAP's way anew, longer for some seconds
        n = [0]
        def plan(y):
            n[0] += 1; more = 90 if 60 < n[0] <= 72 else 260 if 90 < n[0] <= 97 else 900 if 110 < n[0] <= 118 else 0
            return (1, 90, max(100 - y, 0), 0, 80, 180 - y + more)
        out = self.drive(plan, rows=(1, 0, 0), secs=32); a = next(i for i, x in enumerate(out) if x[1] == 3)
        self.assertLess(a, 60); self.assertFalse([x[:2] for x in out[a:] if x[1] < 0])
        n[0] = 0; self.assertLess(self.drive(lambda y: (1, 90, max(100 - y, 0), 0, 80, 180 - y + (250 if y > -40 else 0)), rows=(1, 0, 0), secs=32)[-1][1], 0)   # another, long way
    def test_a_turn_and_its_row(self):
        plan = lambda y: (1, -90, max(100 - y, 0), 0, -1, 3000)
        on = self.drive(plan, rows=(0, 1, 0), secs=32); t = [x for x in on if x[1] == 2]
        self.assertGreater(len(t), 20); self.assertGreaterEqual(t[0][0], -52)                                     # 150 m before it
        self.assertLess(t[5][2][4], -600)                                                                        # to the left
        self.assertFalse([x for x in self.drive(plan, rows=(1, 0, 0), secs=32) if x[1] >= 0])                     # the other row: nothing
    def test_the_mode_of_its_own(self):
        out = self.drive(lambda y: (0, 0, 0, 0, -1, 0), rows=(0, 0, 1)); self.assertTrue(all(x[1] == 0 and not x[2][3] for x in out[5:]))
        out = self.drive(lambda y: (1, 90, 2000 - y, 0, -1, 5000), rows=(0, 0, 1)); self.assertIn(1, {x[1] for x in out})
        ys = [x[2][1] for x in out if x[1] == 1]; self.assertGreater(len(ys), 20)
    def test_the_range_by_the_speed(self):   # 2026-12-31 11:47 "100km 이상이면 500m 까지 해서 적용"
        L = ctypes.CDLL(self.d + '/m.so'); self.assertEqual([L.see(k) for k in (0, 40, 60, 80, 100, 160)], [100, 100, 150, 300, 600, 600])
        v = [L.see(k) for k in range(0, 160)]; self.assertEqual(v, sorted(v)); self.assertLess(L.glide(40, 110, 1000), 320); self.assertGreater(L.glide(40, 110, 12000), 575)
    def test_no_streets_in_an_older_file(self):
        world(self.d + '/old.bin', False); L = ctypes.CDLL(self.d + '/m.so'); self.assertEqual(L.init((self.d + '/old.bin').encode()), 0); self.assertEqual(L.init(b'/nowhere'), 0)
    def test_the_file(self):
        b = (R / 'plugin' / 'roadkind.bin').read_bytes(); h, n = struct.unpack('<II', b[:8]); self.assertEqual(h, 0x32444b52)
        s = struct.unpack('<I', b[8 + n * 8 + 4:8 + n * 8 + 8])[0]; s = (s + 3) & ~3; self.assertEqual(b[s:s + 4], b'STR2'); m = struct.unpack('<I', b[s + 4:s + 8])[0]
        idx = struct.unpack('<%dI' % (2 * m + 2), b[s + 8:s + 8 + 8 * (m + 1)]); self.assertEqual(idx[-1], len(b)); self.assertEqual(list(idx[0::2]), sorted(idx[0::2]))
        at = idx[1::2]; self.assertLessEqual(max(q - p for p, q in zip(at, at[1:])), 20480); self.assertLess(len(b), 27 << 20)
    def test_menu(self):
        c = (R / 'src/cpm.cpp').read_text(); p = (R / 'src/pipon.h').read_text(); f = (R / 'src/firstset.h').read_text(); x = (R / 'plugin/CarPlayMenu.xml').read_text(); h = (R / 'plugin/CarPlayMenu-hud.xml').read_text()
        for name, a in (('kombi_map_end', 2080), ('kombi_map_turn', 2090), ('kombi_ar_map_end', 2100), ('kombi_ar_map_turn', 2110), ('kombi_pip_map', 2120), ('kombi_idle_map', 2130)):
            self.assertIn('{ "%s", %d, %d,' % (name, a, a + 1), c); self.assertIn('{ "%s", false }' % name, f); self.assertIn('"%s"' % name, p)
            for q in (x, h): self.assertRegex(q, r'<(checkbox|radiobutton) action="%d"' % a)
        self.assertIn('OpenStreetMap contributors', (R / 'NOTICE').read_text())
    def test_places_are_not_logged(self):
        p = (R / 'src/pipon.h').read_text(); i = p.index('void mapSeen('); self.assertNotIn('lon', re.sub(r'\(int lon.*?\{', '', ''.join(re.findall(r'snprintf\([^;]*mini map[^;]*;', p))))
        self.assertNotIn('g_mini.lon', p); self.assertNotIn('g_mini.lat', p)
if __name__ == '__main__': unittest.main()
