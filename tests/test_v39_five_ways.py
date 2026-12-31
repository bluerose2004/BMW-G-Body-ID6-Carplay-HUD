"""v3.9 of 2026-12-30, 상허니: a five-way junction has five roads, also when the lanes name four of them (나래 오거리, 08:35)."""
import os, subprocess, tempfile, unittest
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
S = open(os.path.join(HERE, 'src/pipdraw.h')).read()
def cut(a, b): i = S.index(a); return S[i:S.index(b, i)]
SRC = '''#include <stdio.h>
#include <string.h>
#include <stdlib.h>
enum { T_STRAIGHT = 0, T_RIGHT, T_LEFT, T_SLIGHT_R, T_SLIGHT_L, T_SHARP_R, T_SHARP_L, T_UTURN, T_FORK_R, T_EXIT_R, T_NONE, T_KEEP_R = 20, T_FORK_L, T_KEEP_L, T_EXIT_L };
struct Inputs { bool jHeld, jBeside, jIc, jDown, cpRouting, onBridge, mapDown, mapBeside, intoIt; int jRoads, jKind, mapJ, cpTurn, cpLanes, cpLaneNa[8], cpLaneDir[8][3]; char junc[80], road[64]; };
%s
int main(int c, char **v) { Inputs in; memset(&in, 0, sizeof in); in.cpRouting = true; in.cpTurn = atoi(v[1]); strcpy(in.junc, v[2]);
  for (int i = 3; i < c; i++) { char *p = v[i]; int k = 0; while (*p && k < 3) { in.cpLaneDir[i - 3][k++] = strtol(p, &p, 10); if (*p == ',') p++; } in.cpLaneNa[i - 3] = k; in.cpLanes++; }
  int r = junctionOf(in).roads; for (int i = 0; i < 5; i++) if (r >> i & 1) printf("%%d ", -90 + 45 * i); }
'''
class Ways(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.t = tempfile.TemporaryDirectory(); p = os.path.join(cls.t.name, 'a.cpp'); cls.b = os.path.join(cls.t.name, 'a')
        open(p, 'w').write(SRC % cut('enum JKind', 'struct Plan {')); subprocess.check_call(['g++', '-std=c++14', '-w', '-o', cls.b, p])
    @classmethod
    def tearDownClass(cls): cls.t.cleanup()
    def r(self, turn, name, *lanes): return [int(x) for x in subprocess.check_output([self.b, str(turn), name, *lanes], text=True).split()]
    def test_taepyeong(self): self.assertEqual(self.r(2, '나래 오거리 / 달빛교', '-90,-180', '-45', '-45', '-45,45', '90'), [-90, -45, 45, 90])
    def test_five_without_lanes(self): self.assertEqual(self.r(1, '나래 오거리'), [-90, -45, 0, 90]); self.assertEqual(self.r(2, '나래 오거리'), [-90, 0, 45, 90])
    def test_five_some_lanes(self): self.assertEqual(self.r(2, '나래 오거리', '-90', '-45', '45'), [-90, -45, 45, 90]); self.assertEqual(self.r(2, '나래 오거리', '-90', '0', '0'), [-90, 0, 45, 90])
    def test_four(self):
        self.assertEqual(self.r(1, '한들 네거리'), [-90, 0, 90]); self.assertEqual(self.r(3, '한들 네거리'), [-90, 0, 45]); self.assertEqual(self.r(2, '한들 네거리', '-90', '-45', '90'), [-90, -45, 90])
    def test_six(self): self.assertEqual(self.r(2, '한들 육거리'), [-90, -45, 0, 45, 90])
    def test_lanes_say_more_than_the_name(self): self.assertEqual(self.r(2, '한들 네거리', '-90', '-45', '0', '90'), [-90, -45, 0, 90])
    def test_three(self): self.assertEqual(self.r(2, '한들 삼거리', '-90', '90'), [-90, 90])
if __name__ == '__main__': unittest.main()
