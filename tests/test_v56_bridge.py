"""v5.6, 상허니: off the bridge at its side is the way down, in the usual mode too (pipon.h Bridge)."""
import os, subprocess, tempfile, unittest
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
S = open(os.path.join(HERE, 'src/pipon.h')).read()
def run(steps, kmh=50):   # [(kind of the step's structure, its metres)], driven one after another; returns per step: on the bridge at its half
    f = S[S.index('struct Bridge {'):]; f = f[:f.index('\n};\n') + 4]
    body = '''#include <stdio.h>
#include <string.h>
typedef unsigned u32; namespace pipdraw { enum { J_NONE = 0, J_TUNNEL, J_UNDER, J_OVER, J_TOLL }; }
%s
int main() { Bridge b; memset(&b, 0, sizeof b); u32 now = 1000; int k[] = { %s }, m[] = { %s };
for (int i = 0; i < %d; i++) { int half = -1; for (int cm = m[i] * 100; cm > 0; cm -= %d * 1000 / 36 / 5) { now += 200; bool f = b.enters(k[i], cm / 100); bool on = b.step(f, f, k[i] != 0, cm / 100, %d * 1000 / 36, false, now); if (half < 0 && cm < m[i] * 50) half = on; } putchar(half ? 49 : 48); } }''' % (f, ','.join(str(a) for a, _ in steps), ','.join(str(b) for _, b in steps), len(steps), kmh, kmh)
    with tempfile.TemporaryDirectory() as t:
        p = os.path.join(t, 'a.cpp'); open(p, 'w').write(body); subprocess.check_call(['g++', '-o', os.path.join(t, 'a'), p]); return subprocess.check_output([os.path.join(t, 'a')], text=True)
class T(unittest.TestCase):
    def test_up_and_off(self): self.assertEqual(run([(3, 400), (0, 500), (0, 600)]), '010')
    def test_never_up(self): self.assertEqual(run([(0, 400), (0, 500)]), '00')
    def test_too_far(self): self.assertEqual(run([(3, 400), (0, 2500)]), '00')
    def test_tunnel(self): self.assertEqual(run([(1, 400), (0, 500)]), '00')
    def test_both_modes(self): self.assertEqual(S.count('g_bridge.step('), 2)
if __name__ == '__main__': unittest.main()
