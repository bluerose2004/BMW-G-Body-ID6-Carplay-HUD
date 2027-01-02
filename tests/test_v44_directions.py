"""상허니 (2027-01-02 14:20 "경로안내 품질 높여"): a turn driven gives way sooner where the next one is near."""
import subprocess, tempfile, unittest
from pathlib import Path
R = Path(__file__).resolve().parents[1]
H = '#include <stdint.h>\n#include <string.h>\n#include <stdio.h>\n#include <stdlib.h>\ntypedef uint32_t u32; typedef uint8_t u8;\n#include "piprules.h"\n'


def run(src, *a):
    with tempfile.TemporaryDirectory() as d:
        Path(d, 'a.cpp').write_text(H + src); subprocess.run(['clang++', '-std=c++14', '-w', '-I', str(R / 'src'), '-o', d + '/a', d + '/a.cpp'], check=True)
        return [subprocess.run([d + '/a', *map(str, x)], capture_output=True, text=True).stdout.split() for x in a]


class T(unittest.TestCase):
    def test_the_next_turn_near(self):   # 10 m/s: TMAP goes on 10 m before the crossing; how many metres after that the next turn is shown
        src = '''int main(int, char **v) { piprules::Rules r; piprules::In i; memset(&i, 0, sizeof i); i.gear = 5; i.speed = 36; i.route = true; const int turn = atoi(v[1]), next = atoi(v[2]);
 for (int t = 0; t < 600; t++) { i.now = 100000 + t * 100; i.turn = t < 90 ? turn : turn == 1 ? 2 : 1; i.dist = t < 90 ? 100 - t : next + 10 - (t - 90); if (i.dist < 0) i.dist = 0; const piprules::Out o = r.step(i); if (o.released) { printf("%d", t - 90); return 0; } } printf("-1"); }'''
        far, near, mid, slight = [int(x[0]) for x in run(src, [1, 400], [1, 43], [1, 90], [3, 400])]
        self.assertLess(abs(far - 60), 3); self.assertLess(abs(near - 26), 3); self.assertLess(abs(mid - 50), 3); self.assertLess(abs(slight - 40), 3)


    def test_a_roundabout_without_the_cars_data(self):   # 2027-01-01 17:43 .. 17:50: every one of them stood for 12 s
        src = '''int main(int, char **v) { piprules::Rules r; piprules::In i; memset(&i, 0, sizeof i); i.gear = 0; i.speed = -1; i.route = true; const int turn = atoi(v[1]);
 for (int t = 0; t < 600; t++) { i.now = 100000 + t * 100; i.turn = t < 90 ? turn : 1; i.dist = t < 90 ? 100 - t : 510 - (t - 90); const piprules::Out o = r.step(i); if (o.released) { printf("%d", t - 90); return 0; } } printf("-1"); }'''
        r, s, l, plain = [int(x[0]) for x in run(src, [14], [16], [15], [2])]
        self.assertLess(abs(r - 50), 3); self.assertLess(abs(s - 75), 3); self.assertLess(abs(l - 100), 3); self.assertLess(abs(plain - 30), 3)


if __name__ == '__main__': unittest.main()
