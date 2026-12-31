"""v3.6, 상허니: the way to drive of a lane comes apart from its other ways; both must reach the picture (car 2026-12-28 20:21 and 20:25)."""
import os, subprocess, tempfile, unittest
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CASES = {  # highlight, other ways: what must be handed on
    (-90, (0,)): [-90, 0], (90, (0,)): [90, 0], (0, (90,)): [0, 90], (90, ()): [90], (-90, ()): [-90], (0, ()): [0],
    (1000, (90,)): [90], (1000, (-180, -90)): [-180, -90], (1000, ()): [0], (0, (-90, 90)): [0, -90, 90],
    (-90, (-180, 0)): [-90, -180, 0], (0, (0, 90)): [0, 90], (0, (-90, -45, 45, 90)): [0, -90, -45], (-90, (-180,)): [-90, -180],
}
class LaneWays(unittest.TestCase):
    def test_every_way(self):
        body = ''
        for (hl, ang), _ in CASES.items():
            a = ','.join(map(str, ang + (0,)))
            body += '{ const int a[] = {%s}; int o[3]; int n = laneWays(%d, a, %d, o); for (int i = 0; i < n; i++) printf("%%d ", o[i]); puts(""); }\n' % (a, hl, len(ang))
        with tempfile.TemporaryDirectory() as d:
            src = os.path.join(d, 'a.cpp')
            open(src, 'w').write('#include <stdio.h>\n#include "%s/src/laneways.h"\nint main() {\n%s}\n' % (HERE, body))
            subprocess.check_call(['g++', '-fsanitize=address,undefined', '-o', os.path.join(d, 'a'), src])
            out = subprocess.check_output([os.path.join(d, 'a')], text=True).splitlines()
        self.assertEqual([list(map(int, l.split())) for l in out], list(CASES.values()))
    def test_used(self):
        self.assertIn('laneWays(v->lanes[i].hl', open(os.path.join(HERE, 'src/rgkombi.cpp'), encoding='utf-8').read())
if __name__ == '__main__':
    unittest.main()
