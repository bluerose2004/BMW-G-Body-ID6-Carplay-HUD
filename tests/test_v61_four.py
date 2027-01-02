"""v6.1: the G circle's scale, the factory navigation registering anew, the steering wheel's share, the car's values asked for anew."""
import os, re, subprocess, tempfile, unittest
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
rd = lambda f: open(os.path.join(HERE, 'src', f)).read()
def cc(src):
    with tempfile.TemporaryDirectory() as t:
        p = os.path.join(t, 'a.cpp'); open(p, 'w').write(src); subprocess.check_call(['g++', '-w', '-std=c++14', '-I' + os.path.join(HERE, 'src'), '-o', os.path.join(t, 'a'), p])
        return subprocess.check_output([os.path.join(t, 'a')], text=True).split()
class T(unittest.TestCase):
    def test_g(self):
        s = rd('pipdraw.h'); f = s[s.index('inline int gOut('):]; f = f[:f.index('\n}\n') + 3]
        o = [int(x) for x in cc('#include <stdio.h>\n%s\nint main() { for (int i = 0; i < 160; i++) printf("%%d ", gOut(i)); }' % f)]
        self.assertEqual([o[i] for i in (0, 12, 25, 50, 100, 159)], [0, 25, 50, 75, 100, 100]); self.assertEqual(o, sorted(o))
    def retake(self, ev, end):
        return cc('''#include <stdio.h>
#include <string.h>
#include <stdint.h>
typedef unsigned u32;
#include "piprules.h"
int main() { piprules::Retake r; struct { u32 t; int n; } e[] = { %s }; for (u32 t = 1000; t < %d; t += 200) { int n = e[0].n; for (auto &x : e) if (x.t <= t) n = x.n; if (r.step(t, n)) printf("%%u ", t); } }''' % (','.join('{%d,%d}' % x for x in ev), end))
    def test_retake(self):
        self.assertEqual(self.retake([(0, 2)], 60000), [])                              # what was before us is no news
        self.assertEqual(self.retake([(0, 1), (20000, 2)], 60000), ['21000'])
        o = [int(x) for x in self.retake([(0, 0)] + [(20000 + i * 1000, i + 1) for i in range(30)], 90000)]
        self.assertTrue(all(b - a >= 15000 for a, b in zip(o, o[1:])) and 2 <= len(o) <= 3, o)
        self.assertEqual(self.retake([(0, 5), (9000, 0)], 60000), [])                   # the watch began anew
    def test_place(self):
        t = ['집', '우리집', '회사', '', '50 km/h구간', '과속주의', '어린이 보호구역']
        o = cc('#include <stdio.h>\n#include <string.h>\n#include <stdint.h>\ntypedef unsigned u32;\n#include "piprules.h"\nint main() { const char *t[] = { %s }; for (auto x : t) printf("%%d ", piprules::isPlace(x)); }' % ','.join('"%s"' % x for x in t))
        self.assertEqual(o, list('1110000'))
    def test_watch_line(self):
        s = rd('rgkombi.cpp'); self.assertIn('mid == 0x0001 && mt <= 1 && be(m + 8, 2) == 0x0001', s); self.assertIn('fnav_reg=%u', s)
    def test_wheel(self):   # his eight whole turns: nearer, and none far over
        k = int(re.search(r'kSteerTurn = (\d+)', rd('pipon.h'))[1]) / 168
        w = [x * k / y for x, y in ((69, 88), (71, 89), (49, 92), (52, 80), (53, 87), (54, 81), (79, 85), (80, 87))]
        self.assertGreater(sum(w) / 8, .88); self.assertLess(max(w), 1.2); self.assertEqual(rd('pipon.h').count('kSteerTurn / 1000'), 2)
    def test_ask(self):
        s = rd('cpm.cpp'); f = s[s.index('void cdsAskAgain(u32 now) {'):]; f = f[:f.index('\n}\n')]
        for w in ('times < 3 ? 120000u : 600000u', '!g_cdsRemove', 'g_askBarred', '< 45000', 'numIn(g_cdsVal[3]) < 300', 'flagSet(kAskTry, true)'): self.assertIn(w, f)
if __name__ == '__main__': unittest.main()
