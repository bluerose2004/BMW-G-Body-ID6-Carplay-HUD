"""상허니 (logs of 2027-01-02 afternoon): the turn's map does not go for a moment when the car sets off or has left the way shown; a route's first step is not a turn passed."""
import ctypes, os, subprocess, sys, tempfile, unittest
from pathlib import Path
R = Path(__file__).resolve().parents[1]; sys.path.insert(0, str(Path(__file__).resolve().parent)); import test_v43_minimap as M


def rules(body):
    with tempfile.TemporaryDirectory() as d:
        (Path(d) / 'a.cpp').write_text('#include <stdio.h>\n#include <string.h>\ntypedef unsigned u32; typedef unsigned short u16; typedef unsigned char u8;\n#include "%s/src/piprules.h"\n'
            'int main() { piprules::Rules r; piprules::In i; memset(&i, 0, sizeof i); i.gear = 5; i.route = true; i.now = 1000; i.speed = 10; %s }' % (R, body))
        subprocess.check_call(['g++', '-w', '-o', d + '/a', d + '/a.cpp']); return subprocess.check_output([d + '/a'], text=True).split()


SAY = 'auto s = [&](int turn, int dist) { i.turn = turn; i.dist = dist; i.now += 200; piprules::Out o = r.step(i); printf("%d/%d ", (int)o.held, o.dist); }; '


class T(unittest.TestCase):
    def maps(self, after):
        with tempfile.TemporaryDirectory() as d:
            (Path(d) / 'm.cpp').write_text(M.SRC); subprocess.run(['clang++', '-O1', '-w', '-std=c++17', '-shared', '-fPIC', '-I', str(R), '-o', d + '/m.so', d + '/m.cpp'], check=True); w = M.world(d + '/s.bin')
            L = ctypes.CDLL(d + '/m.so'); self.assertEqual(L.init((d + '/s.bin').encode()), 1); o = (ctypes.c_int * 8)()
            for t in range(60):                                                         # 10 m/s north, the turn to the right at y = 200; 118 m before it at the end
                y = -40 + t * 2
                if t % 2 == 0: L.fix(*w(1, y), 100000 + t * 200)
                r = L.step(1, 90, 200 - y, 0, -1, 3000, 0, 1, 0, 1000, 100000 + t * 200, o)
            self.assertEqual(r, 2); return after(L, w, lambda ms, cm: L.step(1, 90, 122, 0, -1, 3000, 0, 1, 0, cm, ms, o))

    def test_setting_off(self):
        def after(L, w, step):
            t = 112000; a = []
            for _ in range(750): t += 200; a.append(step(t, 0))                         # 150 s at the lights: the navigation says no place
            b = [step(t + 200 * k, 150) for k in range(1, 5)]                           # off: its next place comes 0.8 s later
            L.fix(*w(1, 80), t + 900); b += [step(t + 1000 + 200 * k, 300) for k in range(5)]
            c = [step(t + 12000 + 200 * k, 300) for k in range(3)]                      # driving, and no place for 10 s: no map, as before
            return set(a), set(b), set(c)
        self.assertEqual(self.maps(after), ({2}, {2}, {-1}))

    def test_another_step_while_it_stands(self):   # 2026-12-31 16:37 and 16:43:21
        def after(L, w, step):
            o = (ctypes.c_int * 8)(); at = lambda ms, d: L.step(1, 90, d, 0, -1, 3000, 0, 1, 0, 0, ms, o)
            a = [at(112000 + k * 200, 161) for k in range(50)]                         # the same turn, told 39 m farther off: the map stays
            for k in range(70): L.fix(*w(0, 80 + k * 2), 122000 + k * 200); L.step(1, 90, max(120 - k * 2, 0), 0, -1, 3000, 0, 1, 0, 1000, 122000 + k * 200, o)   # up to it, and then the next one
            b = [at(136000 + k * 200, 900) for k in range(60)]
            return set(a), b[0], b[-1]
        self.assertEqual(self.maps(after), ({2}, 2, -1))

    def test_off_the_way(self):
        def after(L, w, step):
            a = []
            for k in range(1, 30): L.fix(*w(45, 80 + k), 112000 + k * 400); a.append(step(112000 + k * 400, 500))   # 45 m beside it
            return a[:8], a[-3:]
        self.assertEqual(self.maps(after), ([2] * 8, [-1] * 3))

    def test_a_route_begins(self):
        self.assertEqual(rules(SAY + 's(2, 0); s(2, 123); s(2, 120);'), ['0/0', '0/123', '0/120'])            # 15:37:23
        self.assertEqual(rules(SAY + 's(2, 181); s(3, 0); s(3, 280);'), ['0/181', '0/0', '0/280'])             # the way found anew
        self.assertEqual(rules(SAY + 's(2, 40); s(2, 20); s(2, 0); s(1, 300);'), ['0/40', '0/20', '0/0', '1/0'])                 # a turn driven: held as before
        self.assertEqual(rules(SAY + 's(2, 30); s(2, 25); s(2, 20); s(1, 300);'), ['0/30', '0/25', '0/20', '1/0'])
        self.assertEqual(rules(SAY + 's(0, 20); s(0, 6); s(1, 6); s(1, 433); s(1, 430);'), ['0/20', '0/6', '0/6', '0/433', '0/430'])   # 13:45:08, into an underpass


if __name__ == '__main__': unittest.main()
