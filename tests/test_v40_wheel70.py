"""2026-12-30, 상허니: the road bends 70 % of what it did with the steering wheel."""
import os, re, subprocess, tempfile, unittest
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
class Wheel(unittest.TestCase):
    def test_bend(self):
        s = open(os.path.join(HERE, 'src/pipon.h')).read(); i = s.index('static int wheelBend('); f = s[i:s.index('  bool calm;', i)]
        with tempfile.TemporaryDirectory() as t:
            p = os.path.join(t, 'a.cpp'); open(p, 'w').write('#include <stdio.h>\n#include <initializer_list>\n%s\nint main() { for (int a : {0, 200, -200, 900, 1800, -1800, 3600, 5100, 9000, -9000}) printf("%%d ", wheelBend(a)); }' % f)
            subprocess.check_call(['g++', '-o', os.path.join(t, 'a'), p]); v = [int(x) for x in subprocess.check_output([os.path.join(t, 'a')], text=True).split()]
        self.assertEqual(v, [0, 0, 0, -207, -473, 473, -1008, -1440, -1440, 1440])
if __name__ == '__main__': unittest.main()
