"""v4.8, 상허니: a lane for the U-turn and the left turn shows one of them (pipdraw.h laneOne)."""
import os, re, subprocess, tempfile, unittest
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
def one(hl, *d):
    s = open(os.path.join(HERE, 'src/pipdraw.h')).read(); f = s[s.index('inline int laneOne('):]; f = f[:f.index('\n}\n') + 3]
    with tempfile.TemporaryDirectory() as t:
        p = os.path.join(t, 'a.cpp')
        open(p, 'w').write('#include <stdio.h>\n%s\nint main() { int d[3] = { %s }, o[3]; int n = laneOne(d, %d, %d, o); for (int i = 0; i < n; i++) printf("%%d ", o[i]); }' % (f, ','.join(map(str, d)), len(d), hl))
        subprocess.check_call(['g++', '-o', os.path.join(t, 'a'), p]); return [int(x) for x in subprocess.check_output([os.path.join(t, 'a')], text=True).split()]
class LaneOne(unittest.TestCase):
    def test_all(self):
        self.assertEqual(one(1000, -180, -90), [-90]); self.assertEqual(one(1000, -90, 180), [-90])     # not ours: the left turn
        self.assertEqual(one(-90, -90, -180), [-90]); self.assertEqual(one(-180, -180, -90), [-180])     # ours: the one to drive
        self.assertEqual(one(180, 180, -90, 0), [180, 0]); self.assertEqual(one(0, 0, -90, -180), [0, -90])
        self.assertEqual(one(-180, -180), [-180]); self.assertEqual(one(1000, -180, 0), [-180, 0]); self.assertEqual(one(90, 90, 0), [90, 0])
if __name__ == '__main__': unittest.main()
