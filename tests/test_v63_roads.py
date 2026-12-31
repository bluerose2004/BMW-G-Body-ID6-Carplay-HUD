"""v6.3: the kind of road from the map (src/roadkind.h, plugin/roadkind.bin)."""
import math, os, re, struct, subprocess, tempfile, unittest
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); BIN = os.path.join(HERE, 'plugin/roadkind.bin')
rd = lambda f: open(os.path.join(HERE, f)).read()
MAIN = r'''#include <cstdio>
#include <fcntl.h>
#include <unistd.h>
#include "%s/src/roadkind.h"
static roadkind::Map m;
int main(int, char **v) { roadkind::Io io = { open(v[1], 0), [](int f, void *p, unsigned long n) -> long { return read(f, p, n); }, [](int f, long o, int w) -> long { return lseek(f, o, w); } };
  if (!m.begin(io)) { puts("no"); return 0; } int a, b; while (scanf("%%d %%d", &a, &b) == 2) { if (!a) { m.lost(); continue; } m.step(a, b); printf("%%d,%%d,%%d,%%d ", m.kind, m.ev, m.side, m.evM); } }'''
class T(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.t = tempfile.TemporaryDirectory(); p = cls.t.name + '/a.cpp'; open(p, 'w').write(MAIN % HERE)
        subprocess.check_call(['g++', '-w', '-O1', '-fsanitize=address,undefined', '-o', cls.t.name + '/a', p])
    @classmethod
    def tearDownClass(cls): cls.t.cleanup()
    def run_(self, f, pts): return subprocess.run([self.t.name + '/a', f], input='\n'.join('%d %d' % p for p in pts), capture_output=True, text=True, check=True).stdout.split()
    def recs(self):
        d = open(BIN, 'rb').read(); n = struct.unpack('<I', d[4:8])[0]; ix = struct.unpack('<%dI' % (2 * n + 2), d[8:16 + 8 * n]); self.assertEqual(d[ix[-1] + 3 & ~3:][:4], b"STR2"); self.assertLess(n, 8000)   # v4.3: the streets of the mini map stand behind it
        for i in range(0, n, 37):
            k, a, e = ix[2 * i], ix[2 * i + 1], ix[2 * i + 3]; self.assertLessEqual(e - a, 6000)
            while a < e:
                b, m = d[a], d[a + 1]; x, y = struct.unpack('<hh', d[a + 7:a + 11]); q = struct.unpack('<%db' % (2 * m - 2), d[a + 11:a + 9 + 2 * m]); ev = d[a + 5]; far = d[a + 6] * 2; a += 9 + 2 * m
                p = [(x + ((k & 0xffff) << 11), y + ((k >> 16) << 11))]
                for j in range(m - 1): p.append((p[-1][0] + q[2 * j], p[-1][1] + q[2 * j + 1]))
                yield b & 7, b >> 3 & 3, p, ev, b >> 5, far
    def test_drive(self):   # along whole links of each kind: known by the middle of nearly all of them
        got = {}
        for k, f, p, ev, side, far in self.recs():
            self.assertLess(ev, 12); self.assertLess(side, 3)
            if not k or f != 3: continue
            o = [(p[0][0] * 1125 // 16, p[0][1] * 1125 // 16)]
            for a, b in zip(p, p[1:]):
                n = max(1, int(math.hypot((b[0] - a[0]) * .68, (b[1] - a[1]) * .85) / 7))
                o += [(int((a[0] + (b[0] - a[0]) * j / n) * 1125 / 16), int((a[1] + (b[1] - a[1]) * j / n) * 1125 / 16)) for j in range(1, n + 1)]
            if len(o) < 24 or len(got.get(k, [])) >= 40: continue
            r = self.run_(BIN, o); got.setdefault(k, []).append(int(r[len(r) * 2 // 3].split(',')[0]) == k)
        for k in (1, 2, 3, 4): self.assertGreater(sum(got[k]) / len(got[k]), .9, (k, got[k]))
    def test_next(self):   # every kind of thing ahead: said while it is driven up to, with its side, nearer and nearer
        got = {}
        for k, f, p, ev, side, far in self.recs():
            if not ev or f != 3 or len(got.get(ev, [])) >= 25: continue
            o = []
            for a, b in zip(p, p[1:]):
                n = max(1, int(math.hypot((b[0] - a[0]) * .68, (b[1] - a[1]) * .85) / 7))
                o += [(int((a[0] + (b[0] - a[0]) * j / n) * 1125 / 16), int((a[1] + (b[1] - a[1]) * j / n) * 1125 / 16)) for j in range(n)]
            if len(o) < 20: continue
            r = [tuple(map(int, x.split(','))) for x in self.run_(BIN, o)]; e = r[-2]
            got.setdefault(ev, []).append(e[1] == ev and e[2] == side and abs(e[3] - far) < 30)
        self.assertEqual(sorted(got)[:2], [1, 2]); self.assertGreaterEqual(len(got), 9)
        for ev, v in got.items(): self.assertGreater(sum(v) / len(v), .75, (ev, v))
    def test_elsewhere(self):   # the sea, another country, a jump: plain, no fault
        self.assertEqual(set(self.run_(BIN, [(1200000000 + i * 900, 310000000 + i * 900) for i in range(50)] + [(5, 5), (2000000000, 1)])), {'0,0,0,0'})
    def test_bad_file(self):
        f = self.t.name + '/x'
        for b in (b'', b'RKD2', b'RKD2' + b'\xff' * 60, open(BIN, 'rb').read()[:3000]): open(f, 'wb').write(b); self.assertEqual(self.run_(f, [(1, 1)]), ['no'])
        open(f, 'wb').write(open(BIN, 'rb').read()[:70000]); self.run_(f, [(1174176000 + i * 800, 334540800 + i * 800) for i in range(60)])
    def test_joined(self):
        h, c, p, d = rd('src/hud.h'), rd('src/cpm.cpp'), rd('src/pipon.h'), rd('src/pipdraw.h')
        self.assertIn('fkt == 0x243 && op == 0xC) navSeen(p + 32, an)', h); self.assertIn('nav.pos %u %u %u', c); self.assertIn('roadSeen(lineOf(b, "nav.pos"), now)', p)
        self.assertIn('enum { V_NONE, V_UP, V_DOWN, V_BR, V_UIN, V_UOUT, V_TIN, V_TOUT, V_OFF, V_FORK, V_JOIN, V_IN }', d); self.assertIn('enum { E_NONE, E_UP, E_DOWN, E_BR, E_UIN, E_UOUT, E_TIN, E_TOUT, E_OFF, E_FORK, E_JOIN, E_IN }', rd('src/roadkind.h'))
        self.assertIn('enum { R_PLAIN, R_OVER, R_UNDER, R_TUNNEL, R_RAMP }', d); self.assertNotRegex(p, r'logLine[^;]*v\[0\]')
        s = rd('carplay-advanced.sh'); self.assertIn('[ -f "$PAYLOAD/roadkind.bin" ]', s); self.assertEqual(s, rd('plugin/remover.sh'))
if __name__ == '__main__': unittest.main()
