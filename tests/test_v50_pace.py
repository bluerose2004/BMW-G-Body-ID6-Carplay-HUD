"""v5.0, 상허니: the pictures' pace gives way when the unit is busy (pipon.h ArPace)."""
import os, subprocess, tempfile, unittest
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
def run(body):
    s = open(os.path.join(HERE, 'src/pipon.h')).read(); f = s[s.index('struct ArPace {'):]; f = f[:f.index('\n};\n') + 4]
    with tempfile.TemporaryDirectory() as t:
        p = os.path.join(t, 'a.cpp')
        open(p, 'w').write('#include <stdio.h>\n#include <string.h>\ntypedef unsigned u32;\n%s\nint main() { ArPace a; memset(&a, 0, sizeof a); u32 now = 5000; auto go = [&](u32 ms, int n) { for (int i = 0; i < n; i++) { now += 200; a.ok(now); a.took(ms, now); } printf("%%d ", a.level); }; %s }' % (f, body))
        subprocess.check_call(['g++', '-o', os.path.join(t, 'a'), p]); return subprocess.check_output([os.path.join(t, 'a')], text=True).split()
class Pace(unittest.TestCase):
    def test_as_measured(self): self.assertEqual(run('go(18, 3000); go(60, 1); go(18, 100);'), ['0', '0', '0'])
    def test_busy_and_back(self): self.assertEqual(run('go(30, 100); go(18, 200); go(18, 200);'), ['1', '1', '0'])
    def test_very_busy_and_back(self): self.assertEqual(run('go(80, 100); go(80, 1000); go(18, 290); go(18, 200); go(18, 400);'), ['2', '2', '2', '1', '0'])
    def test_mark_set_before_inputs(self):   # compose() cleared it after inputs() until v4.9
        s = open(os.path.join(HERE, 'src/pipon.h')).read(); c = s[s.index('u32 compose(u32 now, int &screen) {'):][:900]
        self.assertLess(c.index('g_arFast = false'), c.index('inputs(in, now)')); self.assertEqual(c.count('g_arFast'), 1)
if __name__ == '__main__': unittest.main()
