"""v4.9, 상허니: a turn is over when the steering wheel is let back (pipon.h TurnEnd), and standing in it does not end it (piprules.h)."""
import os, subprocess, tempfile, unittest
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
def run(body):
    s = open(os.path.join(HERE, 'src/pipon.h')).read(); f = s[s.index('struct TurnEnd {'):]; f = f[:f.index('\n};\n') + 4]
    with tempfile.TemporaryDirectory() as t:
        p = os.path.join(t, 'a.cpp')
        open(p, 'w').write('#include <stdio.h>\n#include <string.h>\ntypedef unsigned u32; typedef unsigned short u16; typedef unsigned char u8;\n#include "%s/src/piprules.h"\nconst int kNoSteer = -100000; const int kSteerTurn = 210;\n%s\nint main() { %s }' % (HERE, f, body))
        subprocess.check_call(['g++', '-w', '-o', os.path.join(t, 'a'), p]); return subprocess.check_output([os.path.join(t, 'a')], text=True).split()
# 5 m/s, the wheel at `st` tenths for `n` steps of 200 ms, the heading with it
DRIVE = '''TurnEnd e; memset(&e, 0, sizeof e); u32 now = 100000; int h = 1000000, acc = 0;
auto go = [&](int st, int n, bool here, bool turns) { for (int i = 0; i < n; i++) { now += 200; if (turns) acc -= 500 * st / 100 * 168 / 1000 / 5 * 100; if (i %% 5 == 4) { h += acc; acc = 0; } e.step(500, h, false, st, here, now); } h += acc; acc = 0; now += 200; e.step(500, h, false, st, here, now); };
%s printf("%%d %%d", (int)e.over(1, 6000, now), (int)e.over(-1, 6000, now));'''
class TurnEnd(unittest.TestCase):
    def test_right(self): self.assertEqual(run(DRIVE % 'go(0,5,1,1); go(-3000,20,1,1); go(-100,1,1,1);'), ['1', '0'])
    def test_left(self): self.assertEqual(run(DRIVE % 'go(3000,20,1,1); go(0,1,1,1);'), ['0', '1'])
    def test_still_over(self): self.assertEqual(run(DRIVE % 'go(-3000,20,1,1);'), ['0', '0'])
    def test_lane_change(self): self.assertEqual(run(DRIVE % 'go(-600,5,1,1); go(600,5,1,1); go(0,1,1,1);'), ['0', '0'])
    def test_bend_before(self): self.assertEqual(run(DRIVE % 'go(-3000,20,0,1); go(0,1,0,1);'), ['0', '0'])
    def test_heading_must_agree(self): self.assertEqual(run(DRIVE % 'go(-3000,20,1,0); go(0,1,1,0);'), ['0', '0'])
    def test_let_back_and_again(self):   # v5.0: 45 degrees, straight for 3 s, the rest
        self.assertEqual(run(DRIVE % 'go(-3000,8,1,1); go(0,15,1,1);'), ['0', '0'])
        self.assertEqual(run(DRIVE % 'go(-3000,8,1,1); go(0,15,1,1); go(-3000,8,1,1);'), ['0', '0'])
        self.assertEqual(run(DRIVE % 'go(-3000,8,1,1); go(0,15,1,1); go(-3000,8,1,1); go(0,1,1,1);'), ['1', '0'])
    def test_half_a_turn_and_gone(self):   # v4.0 of 12-30: 나래 오거리: some 35 degrees, then straight on at 40 km/h
        G = DRIVE.replace('(int)e.over(1, 6000, now), (int)e.over(-1, 6000, now)', '(int)e.over(-1, 6000, now, %s, %s), (int)e.over(1, 6000, now, 1100, true)')
        half = 'go(3000,8,1,1); go(0,%d,1,1);'
        self.assertEqual(run(G % (half % 3, 1100, 'true')), ['0', '0'])     # only just let back
        self.assertEqual(run(G % (half % 9, 1100, 'true')), ['1', '0'])
        self.assertEqual(run(G % (half % 9, 1100, 'false')), ['0', '0'])    # the phone still guides to it
        self.assertEqual(run(G % (half % 9, 500, 'true')), ['0', '0'])      # slow: the rest of the turn may follow
        self.assertEqual(run(G % ('go(600,3,1,1); go(0,12,1,1);', 1100, 'true')), ['0', '0'])   # a lane change
    def test_gone_by_the_way_driven(self):   # v4.0, 12-30 18:23:27: some 45 degrees at 28 km/h, the wheel back
        G = DRIVE.replace('(int)e.over(1, 6000, now), (int)e.over(-1, 6000, now)', '(int)e.over(1, 6000, now, 500, true), (int)e.over(1, 6000, now, 500, false)')
        self.assertEqual(run(G % 'go(-3000,9,1,1); go(0,3,1,1);'), ['0', '0'])
        self.assertEqual(run(G % 'go(-3000,9,1,1); go(0,14,1,1);'), ['1', '0'])
    def test_a_roundabout(self):   # 상허니 (2027-01-02 14:42): 5 m/s: in to the right, round to the left, out to the right, straight on
        G = DRIVE.replace('(int)e.over(1, 6000, now), (int)e.over(-1, 6000, now)', '(int)e.ringOver(true), (int)e.ringOver(false)')
        ring = 'go(0,10,1,1); go(-900,8,1,1); go(1500,%d,1,1); go(-900,8,1,1); go(0,%d,1,1);'
        self.assertEqual(run(G % 'go(0,10,1,1); go(-900,8,1,1); go(1500,30,1,1);'), ['0', '0'])   # in it, as long as it takes
        self.assertEqual(run(G % (ring % (30, 3))), ['0', '0']); self.assertEqual(run(G % (ring % (30, 9))), ['1', '0'])      # out of it: 8 m straight
        self.assertEqual(run(G % (ring % (10, 9))), ['1', '0'])
        self.assertEqual(run(G % 'go(0,25,1,1);'), ['0', '0'])                                       # straight up to it
        self.assertEqual(run(G % 'go(0,10,1,1); go(-900,14,1,1); go(0,9,1,1);'), ['0', '0']); self.assertEqual(run(G % 'go(0,10,1,1); go(-900,14,1,1); go(0,20,1,1);'), ['1', '0'])   # the first street
    def test_half_right_with_a_small_wheel(self):   # 18:24:55: never over by 45 degrees
        G = DRIVE.replace('(int)e.over(1, 6000, now), (int)e.over(-1, 6000, now)', '(int)e.over(1, 2500, now, 1000, true), (int)e.over(1, 6000, now, 1000, true)')
        self.assertEqual(run(G % 'go(-400,12,1,1);'), ['0', '0'])                       # in it
        self.assertEqual(run(G % 'go(-400,24,1,1); go(0,7,1,1);'), ['1', '0'])          # straight again
        self.assertEqual(run(G % 'go(0,15,1,1);'), ['0', '0'])                          # 15 m on, not turned yet
        self.assertEqual(run(G % 'go(0,36,1,1);'), ['1', '0'])                          # 36 m on, straight; a right angle is waited for
        self.assertEqual(run(G % 'go(0,36,0,1);'), ['0', '0'])                          # not at the turn
    def test_wheel_still_over(self):   # v4.0, 12-30 20:16: turned round, the wheel not back
        G = DRIVE.replace('(int)e.over(1, 6000, now), (int)e.over(-1, 6000, now)', '(int)e.over(1, 6000, now, 500, true), (int)e.over(1, 6000, now, 500, false)')
        self.assertEqual(run(G % 'go(-3000,10,1,1);'), ['0', '0'])                       # 50 degrees, in it
        self.assertEqual(run(G % 'go(-3000,20,1,1);'), ['1', '0'])                       # all round, the wheel as it was
        self.assertEqual(run(G % 'go(-3000,13,1,1); go(-1500,3,1,1);'), ['1', '0'])      # most of it, half back
        self.assertEqual(run(G % 'go(3000,20,1,1);'), ['0', '0'])                        # the other way
    def test_the_other_way(self):   # 상허니 (2026-12-31 13:38:28): told right, driven left
        G = DRIVE.replace('(int)e.over(1, 6000, now), (int)e.over(-1, 6000, now)', '(int)e.over(1, 6000, now, 900, true), (int)e.over(-1, 6000, now, 900, true)')
        self.assertEqual(run(G % 'go(3000,20,1,1); go(0,3,1,1);'), ['0', '1'])
        self.assertIn('g_turnEnd.over(-side, 6000, now', open(os.path.join(HERE, 'src/pipon.h')).read())
    def test_past_the_middle(self): self.assertEqual(run(DRIVE % 'go(-3000,20,1,1); go(600,2,1,1);'), ['1', '0'])
    def test_no_wheel(self): self.assertEqual(run(DRIVE % 'go(-3000,20,1,1); e.step(500, h, false, kNoSteer, true, now + 200);'), ['0', '0'])
    def test_standing_in_a_turn(self):
        self.assertEqual(run('''piprules::Rules r; piprules::In i; memset(&i, 0, sizeof i); i.gear = 5; i.route = true; i.now = 1000; i.speed = 10; i.turn = 1; i.dist = 5; r.step(i); i.now += 500; r.step(i);
          i.dist = 500; i.turn = 2; i.now += 200; printf("%d ", (int)r.step(i).held); i.speed = 0; bool h = true; for (int k = 0; k < 150; k++) { i.now += 200; h = r.step(i).held; } printf("%d ", (int)h);
          i.turnDone = true; i.now += 200; piprules::Out o = r.step(i); printf("%d %d", (int)o.held, (int)o.released);'''), ['1', '1', '0', '1'])
if __name__ == '__main__': unittest.main()
