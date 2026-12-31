"""v4.3, 상허니 (2026-12-31 14:33): his first drive on a motorway: exits, what runs beside the road, the marks from 2 km on."""
import os, re, subprocess, tempfile, unittest
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
rd = lambda f: open(os.path.join(HERE, 'src', f)).read()
def cc(body):
    with tempfile.TemporaryDirectory() as t:
        p = os.path.join(t, 'a.cpp')
        open(p, 'w').write('#include <stdio.h>\n#include <string.h>\n#define PIPDRAW_HOST\n#define PIPART_HEADER "%s/src/pipart.h"\n#include "%s/src/pipdraw.h"\nusing namespace pipdraw; typedef unsigned u32;\n%s' % (HERE, HERE, body))
        subprocess.check_call(['g++', '-w', '-O1', '-std=c++14', '-o', os.path.join(t, 'a'), p]); return subprocess.check_output([os.path.join(t, 'a')], text=True).split()
class Junctions(unittest.TestCase):
    def j(self, name, turn, road='', mapj='J_OVER', beside=1, down=0):
        return cc('int main() { static Inputs in; in.clear(); in.cpRouting = true; in.cpTurn = %s; strcpy(in.junc, "%s"); strcpy(in.road, "%s"); in.mapJ = %s; in.mapBeside = %d; in.mapDown = %d; const Junc j = junctionOf(in); printf("%%d %%d %%d %%d", j.kind, j.beside, j.ic, j.down); }' % (turn, name, road, mapj, beside, down))
    def test_an_exit_is_no_way_past_a_bridge(self):
        for n, t, r in (('다온IC / 부산', 'T_KEEP_R', ''), ('부산방향', 'T_KEEP_R', '경부고속도로'), ('샛별IC / 보은', 'T_EXIT_R', '경부고속도로')):
            self.assertEqual(self.j(n, t, r), ['0', '0', '1', '0'], n); self.assertEqual(self.j(n, t, r, down=1), ['0', '0', '1', '0'], n)
    def test_in_the_town_as_before(self):
        self.assertEqual(self.j('솔중로', 'T_KEEP_R'), ['3', '1', '0', '0']); self.assertEqual(self.j('솔중로', 'T_KEEP_R', down=1), ['0', '0', '0', '1'])
        self.assertEqual(self.j('나래 지하차도 옆', 'T_KEEP_R', mapj='J_NONE'), ['2', '1', '0', '0'])
    def test_the_turn_that_leads_to_it(self):   # 13:53:48 "솔빛 지하차도 / 새나루", then "솔빛 지하차도" straight on
        for into, want in ((1, '0 0'), (0, '2 1')):
            self.assertEqual(' '.join(cc('int main() { static Inputs in; in.clear(); in.cpRouting = true; in.cpTurn = T_SLIGHT_R; strcpy(in.junc, "솔빛 지하차도 / 새나루"); in.intoIt = %d; const Junc j = junctionOf(in); printf("%%d %%d", j.kind, j.beside); }' % into)), want)
    def test_no_deck_over_an_exit(self): s = rd('pipdraw.h'); f = s[s.index('inline void arInter('):]; self.assertNotIn('deck[4]', f[:f.index('\n}\n')])
class Section(unittest.TestCase):   # 14:08:06 .. 14:13:44: the average took the HUD away at each change; the whole start brings it back within two seconds
    EV = [(0, 1, '100 km/h구간'), (40, 0, ''), (41, 1, ' 97km/h'), (72, 1, '100km/h'), (72.3, 1, '과속주의 '), (73, 1, '100km/h'), (74, 1, ' 93km/h'), (76, 1, '100km/h'), (76.5, 1, ' 93km/h'), (77, 1, ' 97km/h'), (79, 1, ' 93km/h'),
          (81, 1, ' 97km/h'), (83.2, 1, ' 93km/h'), (91, 1, ' 97km/h'), (92, 1, ' 93km/h'), (148, 1, ' 90km/h'), (196, 1, ' 86km/h'), (338, 0, ''), (400, 1, '50 km/h구간'), (420, 0, '')]
    def test_back_at_once(self):
        src = 'using namespace piprules; int main() { Reclaim rc; Repair rp; rp.whole(90000); const char *w; struct { u32 t; bool on; const char *s; } e[] = { { 0, 0, "" }, %s }; int N = sizeof e / sizeof *e, k = 0; for (u32 t = 95000; t < 540000; t += 200) { while (k + 1 < N && e[k + 1].t <= t) k++; w = 0; const bool g = rc.step(t, e[k].on, e[k].s, true, w); const int a = rp.step(t, g, rc.left > 0, rc.sect); if (a) printf("%%c%%u ", a == 2 ? 87 : 112, t - 100000); } }' % ', '.join('{ %d, %d, "%s" }' % (100000 + t * 1000, on, x) for t, on, x in self.EV)
        o = cc('#include "%s/src/piprules.h"\n' % HERE + src)
        W = [int(x[1:]) / 1000 for x in o if x[0] == 'W']
        for t, on, x in self.EV:
            if 41 <= t <= 338: self.assertTrue(any(t < a <= t + 4.6 for a in W), (t, x, W))
        self.assertTrue(any(148 < a <= 148.8 for a in W)); inside = [a for a in W if 41 < a < 345]; self.assertTrue(all(b - a >= 2.6 for a, b in zip(inside, inside[1:])), inside); self.assertLess(len(inside), 16)
        self.assertIn('p', [x[0] for x in o if 400000 < int(x[1:]) < 406000])                                     # an ordinary limit: in place, as before
class Hongdo(unittest.TestCase):    # the overpass that is an underpass now
    def test_kind(self):
        import struct; d = open(os.path.join(HERE, 'plugin/roadkind.bin'), 'rb').read(); n = struct.unpack('<I', d[4:8])[0]; ix = struct.unpack('<%dI' % (2 * n + 2), d[8:16 + 8 * n]); got = {}
        for k in range(n):
            a, e = ix[2 * k + 1], ix[2 * k + 3]
            while a < e:
                i = d[a + 2] | d[a + 3] << 8 | d[a + 4] << 16
                if i in (63389, 49596): got.setdefault(i, set()).add((d[a] & 7, d[a + 5]))
                a += 9 + 2 * d[a + 1]
        self.assertEqual({k: {x[0] for x in v} for k, v in got.items()}, {63389: {2}, 49596: {2}})
class Turns(unittest.TestCase):
    def t(self, name, typ=50):
        s = rd('pipon.h'); w = s[s.index('bool hasWord('):]; w = w[:w.index('\n}\n') + 3]; f = s[s.index('  const bool fork = !jTown'):]; f = f[:f.index('));') + 3]
        return cc(w + 'int main() { const char *road = "%s"; %s printf("%%d", fork); }' % (name, f))[0]
    def test_where_to_is_not_the_place(self):
        for n, want in (('나래 오거리 / 다온IC', '0'), ('다온IC 네거리 / 시청', '0'), ('다온IC / 부산', '1'), ('은빛JC', '1'), ('경부고속도로 / 부산', '1'), ('솔중로', '0')): self.assertEqual(self.t(n), want, n)
class Runs(unittest.TestCase):
    def test_nearer_as_it_drives(self):   # the phase falls with the car's own movement, grows without
        s = rd('pipdraw.h'); self.assertIn('const Q run = Q(255 - arFwd(phase)) / 256;', s)
        self.assertEqual(cc('int main() { g_arFalls = true; printf("%d %d ", arFwd(200), arFwd(100)); g_arFalls = false; printf("%d %d", arFwd(100), arFwd(200)); }'), ['55', '155', '100', '200'])
class Soon(unittest.TestCase):
    def test_marks_from_2km(self):
        o = cc('unsigned char a[W * H * 4], b[W * H * 4]; int diff(int m, int turn) { static Inputs in; for (int k = 0; k < 2; k++) { in.clear(); in.ar = in.arReal = in.cpConnected = in.cpRouting = true; in.arWave = 1700; in.cpTurn = turn; in.cpRemainM = m; in.arM = -1; in.forceScreen = S_GUIDE; in.speed = 100; in.hideGulls = k; for (int i = 0; i < 9; i++) { g_drawNow += 200; draw(k ? b : a, in); } } return memcmp(a, b, sizeof a) != 0; }'
               'int main() { g_drawNow = 1000; printf("%d %d %d %d", diff(11000, T_EXIT_R), diff(2001, T_RIGHT), diff(2000, T_EXIT_R), diff(800, T_RIGHT)); }')
        self.assertEqual(o, ['0', '0', '1', '1'])
if __name__ == '__main__': unittest.main()
