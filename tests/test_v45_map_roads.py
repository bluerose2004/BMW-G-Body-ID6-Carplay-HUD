"""상허니 (2027-01-02 19:05): the mini map: the street under the car stands upright, a wide road is one, the car is on its own side of it; the words clear of the way; date and time in the row."""
import ctypes, math, struct, subprocess, tempfile, unittest
from pathlib import Path
R = Path(__file__).resolve().parents[1]; U = 131072
SRC = r'''
#include <string.h>
#include "src/pipdraw.h"
#include <unistd.h>
#include <fcntl.h>
static long rd(int f, void *p, unsigned long n) { return read(f, p, n); }
static long sk(int f, long o, int w) { return lseek(f, o, w); }
static minimap::Mini G; static pipdraw::Inputs I; static unsigned char px[277 * 160 * 4];
extern "C" int init(const char *f) { roadkind::Io io = { open(f, 0), rd, sk }; return G.begin(io); }
extern "C" void fix(int x, int y, unsigned t) { G.fix(x, y, t); }
// o: the car right of the place (x, y), 0.1 m; what is up, 1/16 degree; points with the other carriageway over against them
extern "C" int roam(int gps, int cm, unsigned now, int x, int y, int *o) {
  minimap::Phone h = { false, 0, 0, 0, -1, 0 }; const minimap::Scene *a = G.step(h, false, false, true, cm, gps, now); if (!a) return -1;
  o[0] = a->car.x - a->v->local(x, y).x; o[1] = a->head; o[2] = 0; for (int i = 0; i < a->v->rs[a->v->nr]; i++) o[2] += a->v->rq[i].x != minimap::kAlone; return a->kind; }
extern "C" int way(int gps, unsigned now, int dist, int x, int y) {   // the way ahead: how far right of (x, y) the car on it is, 0.1 m; 1 << 20: none
  minimap::Phone h = { true, 0, dist, 0, -1, dist + 3000 }; const minimap::Scene *a = G.step(h, false, false, true, 1000, gps, now); return a && a->line ? a->car.x - a->v->local(x, y).x : 1 << 20; }
extern "C" unsigned row(unsigned now, int date, int noDate) {       // what the row under the map says, as a number
  using namespace pipdraw; memset(&I, 0, sizeof I); I.clear(); g_drawNow = now; strcpy(I.song, "Song"); strcpy(I.road, "Road"); I.dateMo = 1; I.dateD = 2; I.weekday = 6; I.clockH = 19; I.clockM = 5; I.hideDate = noDate;
  Canvas c; c.px = px; c.clear(); arLine(c, I, true, 112, date); unsigned s = 0; for (unsigned i = 0; i < sizeof px; i++) s = s * 31 + px[i]; return s; }
'''


def world(path):
    lon, lat = int(127.4 * U), int(36.35 * U); kx = 111320 * math.cos(math.radians(36.35)) / U; ky = 110950 / U; T = {}
    def street(x, y0, y1, one):
        n = 8; p = [(lon + round(x / kx), lat + round((y0 + (y1 - y0) * k / n) / ky)) for k in range(n + 1)]
        for z, w in ((p, one), (p[::-1], 0 if not one else 3 - one)):
            key = (z[0][1] >> 11, z[0][0] >> 11)
            if z is not p and key == (p[0][1] >> 11, p[0][0] >> 11): continue
            T.setdefault(key, []).append(struct.pack('<I', z[0][0] - (key[1] << 11) | z[0][1] - (key[0] << 11) << 11 | 1 << 22 | w << 25 | n << 27) + b''.join(struct.pack('bb', q[0] - r[0], q[1] - r[1]) for r, q in zip(z, z[1:])))
    for k in range(-5, 5): street(0, k * 200, k * 200 + 200, 1); street(-20, k * 200 + 200, k * 200, 1)      # north, and 20 m to its left south
    b = struct.pack('<IIII', 0x32444b52, 1, 0, 24) + struct.pack('<II', 0xffffffff, 24); keys = sorted(T); o = len(b) + 8 + 8 * (len(keys) + 1); idx = b''; body = b''
    for y, x in keys: idx += struct.pack('<II', y << 16 | x, o + len(body)); body += b''.join(T[(y, x)])
    Path(path).write_bytes(b + b'STR2' + struct.pack('<I', len(keys)) + idx + struct.pack('<II', 0xffffffff, o + len(body)) + body)
    return lambda e, n: (int((lon * kx + e) / kx / U * 9216000), int((lat * ky + n) / ky / U * 9216000))


class T(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.d = tempfile.mkdtemp(); (Path(cls.d) / 'm.cpp').write_text(SRC)
        subprocess.run(['clang++', '-O1', '-w', '-std=c++17', '-shared', '-fPIC', '-I', str(R), '-I', str(R / 'src'), '-o', cls.d + '/m.so', cls.d + '/m.cpp'], check=True); cls.w = staticmethod(world(cls.d + '/s.bin'))

    def drive(self, x, gps, south=False, stand=0):
        L = ctypes.CDLL(self.d + '/m.so'); self.assertEqual(L.init((self.d + '/s.bin').encode()), 1); o = (ctypes.c_int * 3)()
        for t in range(75):
            y = (-150 + t * 2) * (-1 if south else 1)
            if t % 2 == 0: L.fix(*self.w(x, y), 100000 + t * 200)
            k = L.roam(gps, 1000, 100000 + t * 200, *self.w(0, y), o)
        for t in range(stand): L.roam(gps, 0, 115000 + t * 200, *self.w(0, y), o)
        self.assertEqual(k, 0); return list(o)

    def test_upright(self):
        for gps in (13, 5760 - 40, 0): self.assertLess(abs(self.drive(2, gps % 5760)[1]), 3, gps)                 # the heading 0.8 degrees to the right, 2.5 to the left
        self.assertLess(abs(self.drive(2, 13, stand=300)[1]), 3)                                                 # and it stays so while the car stands
        self.assertGreater(self.drive(2, 240)[1], 200)                                                           # 15 degrees: no longer this street's

    def test_its_own_side(self):
        self.assertLess(abs(self.drive(-13, 0)[0]), 25)                                                          # north, nearer the other carriageway: on its own
        self.assertLess(abs(self.drive(-6, 2880, south=True)[0] + 200), 25)                                      # south: on the left one

    def test_the_way_on_its_own_side(self):   # 상허니 (19:33, the drive to 해솔 of 1 January, 10:10:38 on): it lay on the other carriageway
        L = ctypes.CDLL(self.d + '/m.so'); self.assertEqual(L.init((self.d + '/s.bin').encode()), 1)
        for t in range(90):
            y = -150 + t * 2
            if t % 2 == 0: L.fix(*self.w(-13, y), 100000 + t * 200)
            k = L.way(0, 100000 + t * 200, 5000 - y, *self.w(0, y))
        self.assertLess(abs(k), 25)

    def test_one_broad_road(self): self.assertGreater(self.drive(0, 0)[2], 20)

    def test_the_next_steps_metres(self):
        s = (R / 'src/pipdraw.h').read_text(); i = s.index('inline void drawMap(Canvas'); self.assertIn('/ 10 : 0) + 80) return;', s[i:s.index('\n}\n', i)])

    def test_date_and_time(self):
        L = ctypes.CDLL(self.d + '/m.so'); L.row.restype = ctypes.c_uint
        a = [L.row(1000000 + k * 500, 1, 0) for k in range(80)]; runs = [v for i, v in enumerate(a) if not i or a[i - 1] != v]
        self.assertEqual(len(set(a)), 3); self.assertEqual(runs[:3], runs[3:6]); self.assertGreaterEqual(min(a.count(v) for v in set(a)), 15)
        for date, no in ((0, 0), (1, 1)): self.assertEqual(len({L.row(2000000 + k * 500, date, no) for k in range(80)}), 2)


if __name__ == '__main__': unittest.main()
