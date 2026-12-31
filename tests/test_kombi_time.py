"""v2.6: the time taking a turn in the one text cell.

Measured in the car: the cell holds about seven Hangul, and a "1:14 the middle dot and a space" prefix leaves four - the street was
all but gone. So the time no longer goes in front of the street: every kTimeEveryMs it takes the whole cell for kTimeShowMs."""
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'src'

HARNESS = r'''
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "kombi.h"
static void out(const char *s) { printf("LOG %s\n", s); fflush(stdout); }
static unsigned g_utc_v = 0;
static unsigned fakeUtc() { return g_utc_v; }
int main(int argc, char **argv) {
  kombi::g_log = out;
  kombi::g_utc = fakeUtc;
  char line[256];
  // utc | eta | etaMode | off | tz | nowMs | street
  while (fgets(line, sizeof line, stdin)) {
    line[strcspn(line, "\n")] = 0;
    unsigned utc = 0, eta = 0, em = 0, off = 0, now = 0; int tz = 540; char road[96] = "";
    int k = 0;
    sscanf(line, "%u %u %u %u %d %u %n", &utc, &eta, &em, &off, &tz, &now, &k);
    snprintf(road, sizeof road, "%s", line + k);
    g_utc_v = utc; kombi::etaMode() = em != 0; kombi::timeOff() = off != 0; kombi::g_carTzMin = tz;
    static kombi::Man m; memset(&m, 0, sizeof m);
    snprintf(m.road, sizeof m.road, "%s", road);
    m.roadFb = true;
    kombi::textApply(m, eta, now);
    printf("CELL [%s] mode=%u fb=%d\n", m.road, m.textMode, m.roadFb ? 1 : 0); fflush(stdout);
  }
  return 0;
}
'''

UTC = 1800000000          # 2027-01-15 08:00:00 UTC = 17:00 in Korea
SHOW, HIDE = 21000, 1000  # inside and outside the time's turn (every 20 s for 4 s)


class TimeTurn(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        src = Path(cls.tmp.name) / 'h.cpp'
        src.write_text(HARNESS)
        cls.exe = Path(cls.tmp.name) / 'h'
        subprocess.run(['c++', '-std=c++11', '-w', '-DKOMBI_HOST', '-I', str(SRC), '-o', str(cls.exe), str(src)], check=True)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def cells(self, lines):
        r = subprocess.run([str(self.exe)], input="\n".join(lines) + "\n", capture_output=True, text=True, timeout=60)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        return [l for l in r.stdout.splitlines() if l.startswith('CELL ')]

    def test_the_street_keeps_the_cell_between_turns(self):
        got = self.cells(["%u %u 0 0 540 %u 올림픽대로" % (UTC, UTC + 74 * 60, HIDE)])
        self.assertEqual(got[0], 'CELL [올림픽대로] mode=0 fb=1')

    def test_the_time_takes_the_whole_cell_on_its_turn(self):
        got = self.cells(["%u %u 0 0 540 %u 올림픽대로" % (UTC, UTC + 74 * 60, SHOW)])
        self.assertIn('1:14', got[0])
        self.assertNotIn('올림픽', got[0])      # the whole cell, so it stays readable
        self.assertIn('mode=1', got[0])
        self.assertIn('fb=0', got[0])           # it changes: a redraw must follow

    def test_the_arrival_clock_with_kombi_eta(self):
        got = self.cells(["%u %u 1 0 540 %u 올림픽대로" % (UTC, UTC + 47 * 60, SHOW)])
        self.assertIn('17:47', got[0])

    def test_switch_off_and_no_arrival_time(self):
        got = self.cells(["%u %u 0 1 540 %u 올림픽대로" % (UTC, UTC + 600, SHOW),
                          "%u 0 0 0 540 %u 올림픽대로" % (UTC, SHOW)])
        self.assertEqual(got[0], 'CELL [올림픽대로] mode=0 fb=1')   # kombi_time_off
        self.assertEqual(got[1], 'CELL [올림픽대로] mode=0 fb=1')   # the iPhone sent no arrival time


if __name__ == '__main__':
    unittest.main()
