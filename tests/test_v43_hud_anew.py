"""v4.3, 상허니 (2026-12-31 22:36): the instruments began the HUD anew: opened again, without blinking (piprules.h Anew, pipon.h)."""
import subprocess, tempfile, unittest
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent


def run(signs, end, own=(), regs=(), warn=(0, 0), start=1000):
    with tempfile.TemporaryDirectory() as d:
        L = lambda v: '{' + ','.join(str(x) for x in list(v) + [0]) + '}'
        Path(d, 'a.cpp').write_text('''#include <stdint.h>
#include <string.h>
#include <stdio.h>
typedef uint32_t u32; typedef uint8_t u8;
#include "piprules.h"
bool in(const u32 *a, int n, u32 t) { for (int i = 0; i < n; i++) if (a[i] == t) return true; return false; }
int main() { u32 S[] = %s, O[] = %s, R[] = %s; piprules::Anew a; int reg = 0; const u32 t0 = %uu; a.opened(t0);
  for (u32 t = 100; t < %uu; t += 100) { const u32 now = t0 + t; if (in(R, %d, t)) reg++; if (in(O, %d, t)) a.own(now); const bool w = t >= %du && t < %du;
    const bool due = a.step(now, reg, w); if (due) { printf("%%u ", t); a.opened(now + 1200); } if (in(S, %d, t)) a.told(now); } }'''
            % (L(signs), L(own), L(regs), start, end, len(regs), len(own), warn[0], warn[1], len(signs)))
        subprocess.run(['clang++', '-std=c++11', '-w', '-I', str(ROOT / 'src'), '-o', d + '/a', d + '/a.cpp'], check=True)
        return [int(x) for x in subprocess.run([d + '/a'], capture_output=True, text=True, timeout=60).stdout.split()]


class T(unittest.TestCase):
    def test_opened_again_once(self): self.assertEqual(run([60000], 200000), [62000])
    def test_nothing_without_a_sign(self): self.assertEqual(run([], 4000000), [])
    def test_the_answer_to_our_own_start(self): self.assertEqual(run([1000, 60000], 200000, own=[57000]), [])
    def test_ours_and_the_factory_registered(self): self.assertEqual(run([60000], 200000, own=[59000], regs=[58000]), [62000])
    def test_two_signs_at_once(self): self.assertEqual(run([60000, 60500, 61000], 200000), [62000])
    def test_not_under_a_warning(self): self.assertEqual(run([60000], 200000, warn=(55000, 90000)), [90000])
    def test_a_sign_that_keeps_coming(self):                                  # every 10 s for an hour: a few times, not 360
        r = run(range(10000, 3600000, 10000), 3600000)
        self.assertLessEqual(len(r), 9, r); self.assertGreaterEqual(min(b - a for a, b in zip(r, r[1:])), 30000)
    def test_after_a_quiet_hour_quick_again(self): self.assertEqual(run([60000, 100000, 140000, 4000000], 4100000)[-1], 4002000)
    def test_the_clock_runs_over(self): self.assertEqual(run([60000], 200000, start=4294920000), [62000])
    def test_wired(self):
        s = (ROOT / 'src/pipon.h').read_text()
        self.assertEqual(s.count('g_anew.step('), 1); self.assertEqual(s.count('g_anew.own('), 1); self.assertEqual(s.count('g_anew.opened('), 1)
        self.assertIn('closeAll(!g_bmw);\n      alive(now);', s)


if __name__ == '__main__':
    unittest.main()
