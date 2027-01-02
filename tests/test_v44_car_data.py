"""상허니 (logs of 2027-01-01): the car's data stayed off after one start shorter than 30 s; the turn's map went while the car stood at a red light."""
import subprocess, tempfile, unittest
from pathlib import Path
R = Path(__file__).resolve().parents[1]


class T(unittest.TestCase):
    def test_nothing_is_off_for_good(self):
        s = (R / 'src/cpm.cpp').read_text(); cut = lambda a: s[s.index(a):s.index('\n}\n', s.index(a)) + 3]
        with tempfile.TemporaryDirectory() as d:
            names = [n for n in ('kCdsTry', 'kCdsOff', 'kCdsFail1', 'kCdsFail2', 'kCdsLate', 'kKickTry', 'kKickOnce', 'kKickOff')]
            c = '#include <initializer_list>\n#include <fcntl.h>\n#include <unistd.h>\n#include <stdio.h>\nvoid logLine(const char *) {}\n' + ''.join('const char *const %s = "%s/%s";\n' % (n, d, n) for n in names)
            c += cut('bool flagGet(const char *path) {') + cut('void flagSet(const char *path, bool on) {') + cut('bool offStands(const char *path') + cut('int guardIn(const char *tryF') + cut('int cdsHow() {') + '''
// s: ends before 30 s, m: ends before the late minute is over, x: the reading itself kills the HMI, l: a long start, r: Restart in the menu
int main(int, char **v) { for (const char *p = v[2]; *p; p++) {
  if (*p == 'r') { for (const char *f : { kCdsTry, kCdsOff, kCdsFail1, kCdsFail2, kCdsLate }) unlink(f); continue; }
  if (v[1][0] == 'k') { const int k = guardIn(kKickTry, kKickOnce, kKickOff, "x"); putchar('0' + k); if (k == 1 || (k && *p != 's')) { flagSet(kKickTry, true); if (*p == 'l') { unlink(kKickTry); unlink(kKickOnce); } } continue; }
  const int h = cdsHow(); putchar('0' + h); if (!h) continue;
  if (h == 1 || *p == 'x' || *p == 'l') flagSet(kCdsTry, true);
  if (*p == 'l') { unlink(kCdsTry); unlink(kCdsFail1); unlink(kCdsFail2); unlink(kCdsLate); } } }'''
            Path(d, 'a.cpp').write_text(c); subprocess.run(['clang++', '-w', '-o', d + '/a', d + '/a.cpp'], check=True)
            def go(x, w='c'):
                for n in names: Path(d, n).unlink(missing_ok=True)
                return subprocess.run([d + '/a', w, x], capture_output=True, text=True).stdout
            self.assertEqual(go('slssl'), '11111')
            self.assertEqual(go('ssssssll'), '11122221')       # any number of short starts: the long one has the car's data, a minute late; then as ever
            self.assertEqual(go('xxxxxxxxxxx'), '11120002000')  # a reading that kills the HMI: three starts of four are left alone
            self.assertEqual(go('xxxxxrl'), '111201')
            self.assertEqual(go('ssssssssll', 'k'), '1222222221'); self.assertEqual(go('xxxxxx', 'k'), '120002')

    def test_restart_takes_it_back(self): self.assertIn('$c/cds_* $c/kick_*', (R / 'plugin/usb.sh').read_text())


class Map(unittest.TestCase):
    def test_the_turn_stays_while_the_car_stands(self):
        import ctypes, sys; sys.path.insert(0, str(Path(__file__).resolve().parent)); import test_v43_minimap as M
        with tempfile.TemporaryDirectory() as d:
            (Path(d) / 'm.cpp').write_text(M.SRC); subprocess.run(['clang++', '-O1', '-w', '-std=c++17', '-shared', '-fPIC', '-I', str(R), '-o', d + '/m.so', d + '/m.cpp'], check=True); w = M.world(d + '/s.bin')
            for all_ in (0, 1):
                L = ctypes.CDLL(d + '/m.so'); self.assertEqual(L.init((d + '/s.bin').encode()), 1); o = (ctypes.c_int * 8)()
                for t in range(100):                                                    # 10 m/s north, a right turn at y = 200; it stops 40 m before it
                    y = -40 + t * 2
                    if t % 2 == 0: L.fix(*w(1, y), 100000 + t * 200)
                    r = L.step(1, 90, 200 - y, 0, -1, 3000, 0, 1, all_, 1000, 100000 + t * 200, o)
                self.assertEqual(r, 2)
                for s in range(0, 180 * 5): r = L.step(1, 90, 200 - y, 0, -1, 3000, 0, 1, all_, 0, 120000 + s * 200, o); self.assertEqual(r, 2, (all_, s / 5))


class Hold(unittest.TestCase):
    def test_the_next_step_without_the_cars_speed(self):
        with tempfile.TemporaryDirectory() as d:
            Path(d, 'a.cpp').write_text('''#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
typedef uint32_t u32; typedef uint8_t u8;
#include "piprules.h"
int main(int, char **v) { piprules::Rules r; piprules::In i; memset(&i, 0, sizeof i); i.gear = 5; i.speed = atoi(v[1]); i.route = true;
  for (int t = 0; t < 400; t++) { const int m = t; i.now = 100000 + t * 100; i.turn = m < 90 ? 1 : 2; i.dist = m < 90 ? 100 - m : 490 - m; const piprules::Out o = r.step(i); if (o.released) { printf("%d", t - 90); return 0; } } printf("-1"); }''')
            subprocess.run(['clang++', '-std=c++14', '-w', '-I', str(R / 'src'), '-o', d + '/a', d + '/a.cpp'], check=True)
            go = lambda s: int(subprocess.run([d + '/a', str(s)], capture_output=True, text=True).stdout)
            self.assertLess(abs(go(-1) - 30), 4); self.assertEqual(go(0), -1)          # 10 m/s: 3 s; a car that says 0 km/h stands: as before


if __name__ == '__main__': unittest.main()
