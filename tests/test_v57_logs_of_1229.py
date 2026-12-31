"""v5.7, 상허니: what his logs of 29 Dec evening showed, replayed."""
import os, subprocess, tempfile, unittest
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
rd = lambda f: open(os.path.join(HERE, 'src', f)).read()
def cc(src, *inc):
    with tempfile.TemporaryDirectory() as t:
        p = os.path.join(t, 'a.cpp'); open(p, 'w').write(src)
        subprocess.check_call(['g++', '-w', '-std=c++14', '-I' + os.path.join(HERE, 'src'), '-o', os.path.join(t, 'a'), p]); return subprocess.check_output([os.path.join(t, 'a')], text=True).split()
class Distance(unittest.TestCase):   # 19:21:33: the next turn named while the distance is still the old one's 0 m
    def view(self, steps):
        s = rd('rghook.c'); a = s.index('static struct { u32 idx, dist, ms; int on; } jump;'); f = s[a:]; f = f[:f.index('  if (!st.has_next')] + '  return st.cur_idx;\n}\n'
        return cc('''#include <stdio.h>
typedef unsigned u32; static u32 clk; static u32 rg_now_ms() { return clk; }
struct rgs_man { int used; u32 type, dist; }; static struct { u32 cur_idx, next_idx, dist, dist_units; int has_cur, has_next; char dist_s[8]; } st;
static rgs_man men[64]; static rgs_man *man_get(u32 i) { return &men[i]; } static void fmt_dist(char *o, u32 c, u32 m, u32) { snprintf(o, c, "%%u", m); }
%s
int main() { int s[][3] = { %s }; for (auto &x : s) { u32 oc = st.cur_idx, od = st.dist; int had = st.has_cur; clk += x[2]; men[x[0]] = { 1, 2, (u32)(x[0] == 27 ? 436 : x[0] == 30 ? 183 : x[0] == 32 ? 0 : 177) };
 st.cur_idx = x[0]; st.dist = x[1]; st.has_cur = 1; jump_seen(oc, had, od); u32 d; char t[16]; cur_view(&d, t, sizeof t); printf("%%u ", d); } }''' % (f, ','.join('{%d,%d,%d}' % x for x in steps)))
    def test_as_logged(self): self.assertEqual(self.view([(27, 19, 0), (27, 1, 1000), (27, 0, 1000), (30, 0, 1100), (30, 0, 1000), (32, 0, 100), (35, 0, 100), (35, 0, 60), (35, 170, 900)]), '19 1 0 183 183 0 177 177 170'.split())
    def test_far_is_left(self): self.assertEqual(self.view([(27, 111, 0), (30, 111, 100)]), ['111', '111'])
    def test_not_for_ever(self): self.assertEqual(self.view([(27, 0, 0), (30, 0, 100), (30, 0, 1000), (30, 0, 2500)])[-1], '0')
class Rules(unittest.TestCase):
    def go(self, body): return cc('#include <stdio.h>\n#include <string.h>\n#include <stdint.h>\ntypedef unsigned u32;\n#include "piprules.h"\nusing namespace piprules;\nint main() { %s }' % body)
    def test_told_twice(self):   # driven, let go, and told again at 0 m: no second hold
        o = self.go('Rules r; In i; memset((void *)&i, 0, sizeof i); i.gear = 5; i.speed = 18; i.route = true; auto s = [&](u32 t, int turn, int d, bool done) { i.now = t; i.turn = turn; i.dist = d; i.turnDone = done; Out o = r.step(i); printf("%d/%d ", o.turn, o.dist); }; s(1000,1,10,0); s(2000,1,0,0); s(2200,3,183,0); s(2400,3,183,1); s(2600,3,183,0); s(2800,1,0,0); s(3000,3,177,0); s(3200,3,177,0);')
        self.assertEqual(o[2], '1/0'); self.assertEqual(o[3], '3/183'); self.assertEqual(o[-2:], ['3/177', '3/177'])
    def starts(self, ev):   # [(ms, on, words)] -> route starts
        return self.go('Reclaim r; const char *w; int n = 0; struct { u32 t; bool on; const char *s; } e[] = { %s }; for (u32 t = 1000; t < 30000; t += 200) { int k = 0; while (k + 1 < (int)(sizeof e / sizeof *e) && e[k + 1].t <= t) k++; w = 0; if (r.step(t, e[k].on, e[k].s, true, w)) n++; } printf("%%d", n);' % ','.join('{%d,%s,"%s"}' % (a, 'true' if b else 'false', c) for a, b, c in ev))
    def test_comes_and_goes(self): self.assertEqual(self.starts([(0, 0, ''), (3000, 1, 'a'), (15000, 0, '')]), ['4'])
    def test_flaps(self): self.assertEqual(self.starts([(0, 0, ''), (3000, 1, 'a'), (12000, 0, ''), (12800, 1, 'a'), (25000, 1, 'a')]), ['3'])
class Bridge(unittest.TestCase):
    def test_onto(self):
        s = rd('pipdraw.h'); a = s.index('inline bool jHas('); f = s[a:s.index('inline int jBit(')]
        o = cc('#include <stdio.h>\n%s\nint main() { printf("%%d %%d %%d %%d", ontoBridge("가온 네거리 / 가온 고가차도", "가온 고가차도 / 솔중로"), ontoBridge("교차로", "가온 고가차도 / 솔중로"), ontoBridge("가온 네거리 / 가온 고가차도", "서다온역 네거리 / 다온역"), ontoBridge("", "가온 고가차도 / 솔중로")); }' % f)
        self.assertEqual(o, ['1', '0', '0', '0'])
class Lanes(unittest.TestCase):
    def test_row_goes_with_the_start(self):
        s = rd('pipon.h'); f = s[s.index('bool replayRoute() {'):][:900]; self.assertIn('if (!belowSend(w))', f)
if __name__ == '__main__': unittest.main()
