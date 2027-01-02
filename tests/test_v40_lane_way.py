"""2026-12-30, 상허니: a lane to take goes to the KOMBI with several arrows with the way to drive alone (until 2 January 2027 the factory's own pairs went whole)."""
import os, re, subprocess, tempfile, unittest
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
S = open(os.path.join(HERE, 'src/kombi.h'), encoding='utf-8').read()
CASES = [  # kind (1 take, 2 other), arrow, other ways -> how many others stay
    (1, 'kHalfRight', ['kLeft'], 0), (1, 'kStraight', ['kLeft'], 0), (1, 'kLeft', ['kStraight'], 0), (1, 'kStraight', ['kRight'], 0), (1, 'kRight', ['kStraight'], 0),
    (1, 'kLeft', ['kUturnLeft'], 0), (1, 'kLeft', ['kUturnLeft', 'kStraight'], 0), (1, 'kStraight', ['kHalfLeft'], 0), (1, 'kRight', ['kHalfRight'], 0),
    (1, 'kHalfRight', [], 0), (2, 'kLeft', ['kHalfRight'], 1)]
class Way(unittest.TestCase):
    def test_pairs(self):
        body = ''.join('{ Lanes l; memset(&l, 0, sizeof l); l.n = 1; l.kind[0] = %d; l.arrow[0] = %s; %s l.extraCount[0] = %d; onlyTheWay(l, 0); printf("%%u ", l.extraCount[0]); if (l.arrow[0] != %s) return 1; }\n'
                       % (k, a, ' '.join('l.extra[0][%d] = %s;' % (j, x) for j, x in enumerate(e)), len(e), a) for k, a, e, _ in CASES)
        with tempfile.TemporaryDirectory() as t:
            p = os.path.join(t, 'a.cpp')
            open(p, 'w').write('#include <stdio.h>\n#include <string.h>\n#include "%s/src/kombi.h"\nusing namespace kombi;\nint main() {\n%s}\n' % (HERE, body))
            r = subprocess.run(['clang++', '-w', '-std=c++14', '-I', os.path.join(HERE, 'src'), '-o', os.path.join(t, 'a'), p], capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stderr[-1500:])
            self.assertEqual([int(x) for x in subprocess.check_output([os.path.join(t, 'a')], text=True).split()], [c[3] for c in CASES])
    def test_under_our_picture(self):
        self.assertIn('kombi::onlyTheWay(o, (u32)i);', open(os.path.join(HERE, 'src/pipbelow.h'), encoding='utf-8').read())
    def test_used(self):
        self.assertIn('onlyTheWay(m.lanes, i);', S)
if __name__ == '__main__': unittest.main()
