"""v4.0, 상허니 (2026-12-30 20:13): bridges, underpasses and turns close together lay over one another in the AR picture. The lines end at the walls
(arWallsAt, arGapOut), are open where another road goes (arCutS), and the turn's roads wait for the bridge before it (arScene waits)."""
import os, subprocess, tempfile, unittest
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MAIN = r'''#include <stdio.h>
#include <string.h>
#include "%s/src/pipdraw.h"
using namespace pipdraw;
static u8 px[W * H * 4];
static int right(Canvas &c) { int n = 0; for (int y = 60; y < 140; y++) for (int x = 150; x < W; x++) n += px[(y * W + x) * 4 + 1] > 90; return n; }
int main() {
  Canvas c; c.px = px; g_drawNow = 1000;
  const ArLanes l = { 3, 2 };   // three lanes, the car in the right one: a solid line at its right
  arClearOf(); arCrossNo(); arSteer(0); memset(px, 0, sizeof px); arLaneLines(c, l, 0, kArEnd, 232, 0, 100, 100, 2); const int all = right(c);
  arCutS = 1; arCutA = 6; memset(px, 0, sizeof px); arLaneLines(c, l, 0, kArEnd, 232, 0, 100, 100, 2); const int cut = right(c);
  arCutS = -1; memset(px, 0, sizeof px); arLaneLines(c, l, 0, kArEnd, 232, 0, 100, 100, 2); const int other = right(c);
  arClearOf(); memset(px, 0, sizeof px); arLaneLines(c, l, 0, kArEnd, 232, 0, 100, 100, 2); const int again = right(c);
  const Q a = arWallsAt(20, 256), b = arWallsAt(20, 0), f = arWallsAt(3, 256, 100), g = arWallsAt(3, 256, 7000);
  printf("%%d %%d %%d %%d %%d %%d %%d %%d", all, cut, other, again, (int)(a < 10), (int)(b > 90), (int)(f < 5), (int)(g > 90)); }'''
class T(unittest.TestCase):
    def test_lines(self):
        with tempfile.TemporaryDirectory() as t:
            p = t + '/a.cpp'; open(p, 'w').write(MAIN % HERE); subprocess.check_call(['g++', '-w', '-O1', '-std=c++14', '-o', t + '/a', p]); o = [int(v) for v in subprocess.check_output([t + '/a'], text=True).split()]
        self.assertGreater(o[0], 60); self.assertLess(o[1], o[0] * .8); self.assertEqual(o[2], o[0]); self.assertEqual(o[3], o[0]); self.assertEqual(o[4:], [1, 1, 1, 1])
if __name__ == '__main__': unittest.main()
