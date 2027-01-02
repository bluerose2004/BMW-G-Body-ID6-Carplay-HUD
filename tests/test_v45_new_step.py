"""상허니 (2027-01-02 20:46): TMAP's next step before the metres to it: "arrival, 0 m" is not shown 7.7 km before (pipon.h newStep)."""
import os, subprocess, tempfile, unittest
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def run(steps):
    s = open(os.path.join(HERE, 'src/pipon.h')).read(); f = s[s.index('void newStep(State &s) {'):]; f = f[:f.index('\n}\n') + 3]
    say = ''.join('set(%d, "%s", %d, %d, %d, "%s"); newStep(s); printf("%%d ", s.dist);\n' % x for x in steps)
    with tempfile.TemporaryDirectory() as t:
        p = os.path.join(t, 'a.cpp')
        open(p, 'w').write('#include <stdio.h>\n#include <string.h>\ntypedef unsigned u32;\nstruct State { int have, known, type, dist, nx, ntype, nstep; char road[128], nroad[64]; };\n%s\nint main() { State s; auto set = [&](int t, const char *r, int d, int nt, int ns, const char *nr) '
                           '{ memset(&s, 0, sizeof s); s.have = s.known = 1; s.type = t; strcpy(s.road, r); s.dist = d; s.nx = nt > 0; s.ntype = nt; s.nstep = ns; strcpy(s.nroad, nr); };\n%s}' % (f, say))
        subprocess.check_call(['g++', '-w', '-o', os.path.join(t, 'a'), p]); return [int(x) for x in subprocess.check_output([os.path.join(t, 'a')], text=True).split()]


class T(unittest.TestCase):
    def test_arrival(self):
        self.assertEqual(run([(1, 'A', 13, 12, 7736, 'B'), (1, 'A', 0, 12, 7736, 'B'), (12, 'B', 0, 0, 0, ''), (12, 'B', 0, 0, 0, ''), (12, 'B', 7720, 0, 0, ''), (12, 'B', 7706, 0, 0, '')]), [13, 0, 7736, 7736, 7720, 7706])

    def test_the_metres_of_the_one_before(self): self.assertEqual(run([(3, 'U', 6, 2, 438, 'R'), (2, 'R', 6, 1, 959, 'L'), (2, 'R', 433, 1, 959, 'L')]), [6, 438, 433])

    def test_true_ones_stay(self):
        self.assertEqual(run([(1, 'A', 5, 2, 43, 'B'), (2, 'B', 0, 0, 0, ''), (2, 'B', 40, 0, 0, '')]), [5, 0, 40])          # 43 m on: as told
        self.assertEqual(run([(1, 'A', 90, 2, 700, 'B'), (2, 'B', 30, 0, 0, ''), (2, 'B', 20, 0, 0, '')]), [90, 30, 20])      # another way, not the step told
        self.assertEqual(run([(2, 'B', 30, 12, 700, 'C'), (2, 'B', 10, 12, 700, 'C'), (2, 'B', 0, 12, 700, 'C')]), [30, 10, 0])


if __name__ == '__main__': unittest.main()
