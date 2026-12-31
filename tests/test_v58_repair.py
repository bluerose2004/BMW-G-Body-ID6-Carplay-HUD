"""v5.8, 상허니: the factory's lane row stays and nothing blinks when the car's warning comes, changes and goes: his 18:21 (29 Dec) replayed."""
import os, subprocess, tempfile, unittest
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
def run(ev, end, opened):
    src = '''#include <stdio.h>
#include <string.h>
#include <stdint.h>
typedef unsigned u32;
#include "piprules.h"
using namespace piprules;
int main() { Reclaim rc; Repair rp; rp.whole(%d); const char *w; struct { u32 t; bool on; const char *s; } e[] = { %s }; const int N = sizeof e / sizeof *e;
for (u32 t = %d; t < %d; t += 200) { int k = 0; while (k + 1 < N && e[k + 1].t <= t) k++; w = 0; const bool go = rc.step(t, e[k].on, e[k].s, true, w); const int a = rp.step(t, go, rc.left > 0); if (a) printf("%%c%%u ", a == Repair::kPart ? 'p' : 'W', t); } }''' % (opened, ','.join('{%d,%s,"%s"}' % (a, 'true' if b else 'false', c) for a, b, c in ev), ev[0][0], end)
    with tempfile.TemporaryDirectory() as t:
        p = os.path.join(t, 'a.cpp'); open(p, 'w').write(src); subprocess.check_call(['g++', '-w', '-std=c++14', '-I' + os.path.join(HERE, 'src'), '-o', os.path.join(t, 'a'), p])
        return subprocess.check_output([os.path.join(t, 'a')], text=True).split()
Z, O = '30 km/h구간', '과속주의 '
LOG = [(100000, 1, Z), (154000, 1, O), (157000, 1, Z), (170000, 0, ''), (171000, 1, Z), (177000, 0, '')]
class T(unittest.TestCase):
    def test_1821(self):          # v5.3: seven whole starts in 26 s
        o = [x for x in run(LOG, 182000, 90000) if int(x[1:]) >= 154000]
        self.assertLessEqual(sum(x[0] == 'W' for x in o), 1, o); self.assertGreaterEqual(sum(x[0] == 'p' for x in o), 4, o)
    def test_one_a_minute(self):
        w = [int(x[1:]) for x in run([(1000 + i * 4000, i % 2, 'a') for i in range(150)], 600000, 0) if x[0] == 'W']
        self.assertTrue(all(b - a >= 60000 for a, b in zip(w, w[1:])), w)
    def test_safeguard_comes(self): self.assertEqual([x[0] for x in run([(1000, 0, ''), (100000, 1, 'a')], 300000, 1000)], ['p', 'p', 'W'])
    def test_nothing_without_a_warning(self): self.assertEqual(run([(1000, 0, '')], 600000, 0), [])
    def test_the_loop(self):
        s = open(os.path.join(HERE, 'src/pipon.h')).read(); self.assertIn('g_repair.step(now, go, rc.left > 0, rc.sect)', s); self.assertIn('kPart && repairPart()', s)
if __name__ == '__main__': unittest.main()
