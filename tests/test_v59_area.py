"""v5.9, 상허니: what the HUD shows of our picture (pipdraw.h seenTo), and that what stands at the ends keeps to it."""
import os, re, subprocess, tempfile, unittest
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
S = open(os.path.join(HERE, 'src/pipdraw.h')).read()
f = S[S.index('inline int seenTo('):]; f = f[:f.index('\n}\n') + 3]
with tempfile.TemporaryDirectory() as t:
    p = os.path.join(t, 'a.cpp'); open(p, 'w').write('#include <stdio.h>\n%s\nint main() { for (int x = 0; x < 277; x++) printf("%%d ", seenTo(x)); }' % f)
    subprocess.check_call(['g++', '-o', os.path.join(t, 'a'), p]); SEEN = [int(x) for x in subprocess.check_output([os.path.join(t, 'a')], text=True).split()]
class Area(unittest.TestCase):
    def test_as_measured(self):   # whole to 142 at x 46..238 (his photo), less at the ends
        self.assertEqual({SEEN[x] for x in range(46, 239)}, {142}); self.assertEqual((SEEN[0], SEEN[20], SEEN[256], SEEN[266]), (130, 134, 125, 117))
    def test_no_cars_beside(self):   # v6.0, 상허니 "후측방 경고 차 표시는 하지말자. 레이아웃을 망가뜨린다": all of it is out, the question to the car too
        for n in ('pipdraw.h', 'pipon.h', 'cpm.cpp', 'hud.h', 'texts.py'):
            t = open(os.path.join(HERE, 'src', n)).read()
            for w in ('drawBeside', 'kombi_mirror', 'g_msgHook', 'D347', 'mir::'): self.assertNotIn(w, t, n)
        self.assertFalse(os.path.exists(os.path.join(HERE, 'src/pipmirror.h')))
    def test_gear_song_lanes(self):
        self.assertEqual(S.count('gearBox(c, in, low ? 23 : 30, low ? 72 : 109)'), 2)
        for x in range(36, 76): self.assertLessEqual(109 + 28 + 3 - 1, SEEN[x] + 1)
        self.assertIn('laneRow(c, in, p, 138, 129, false, 200)', S); self.assertLessEqual(129 + 11 + 3 - 1, SEEN[138])
if __name__ == '__main__': unittest.main()
