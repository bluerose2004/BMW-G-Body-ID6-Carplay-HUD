"""v2.7 안심주행: the date, the clock and a song in the text cell with no destination set.

With no route the iPhone guides nothing, so up to v2.6 the cluster stayed empty. The worker now fills the cell itself: the date
("12.18 (금)") and the clock take turns, and a new song still wins for its five seconds. The arrow is kombi_idle_dir, never a turn.
"""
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
static char g_place_v[96];
static int fakePlace(char *o, unsigned cap) {
  unsigned k = 0;
  for (const char *q = g_place_v; *q && k + 1 < cap; q++) o[k++] = *q;
  o[k] = 0;
  return k ? 1 : 0;
}
int main(void) {
  kombi::g_log = out;
  kombi::g_utc = fakeUtc;
  kombi::g_place = fakePlace;
  if (getenv("IDLE_ALL")) { kombi::idleItems().date = true; kombi::idleItems().song = true; }  // v3.8: as kombi_idle_all
  if (getenv("IDLE_COMPASS")) kombi::idleItems().compass = true;
  char line[256];
  while (fgets(line, sizeof line, stdin)) {   // utc | tz | nowMs | dir
    unsigned utc = 0, now = 0; int tz = 540, dir = 1; char place[96] = "";
    int k = 0;
    if (sscanf(line, "%u %d %u %d %n", &utc, &tz, &now, &dir, &k) < 4) continue;
    line[strcspn(line, "\n")] = 0;
    snprintf(place, sizeof place, "%s", k ? line + k : "");
    snprintf(g_place_v, sizeof g_place_v, "%s", place);
    g_utc_v = utc; kombi::g_carTzMin = tz; kombi::g_idleDir = dir;
    static kombi::Man m;
    kombi::idleMan(m, now);
    printf("IDLE [%s] dir=%d mode=%u dist=[%s] fb=%d\n", m.road, m.dir, m.textMode, m.dist, m.roadFb ? 1 : 0);
    fflush(stdout);
  }
  return 0;
}
'''

# 2026-12-18 is a Friday. 08:00 UTC = 17:00 in Korea, so the local date is still the 18th.
UTC = 1797580800
DATE_TURN, CLOCK_TURN = 1000, 9000   # the two halves of the 8 s + 8 s cycle


class Idle(unittest.TestCase):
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

    def rows(self, lines, all_slots=False, compass=False):
        import os
        env = dict(os.environ)
        env.pop('IDLE_ALL', None)
        env.pop('IDLE_COMPASS', None)
        if all_slots:
            env['IDLE_ALL'] = '1'
        if compass:
            env['IDLE_COMPASS'] = '1'
        r = subprocess.run([str(self.exe)], input="\n".join(lines) + "\n", capture_output=True, text=True, timeout=60, env=env)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        return [l for l in r.stdout.splitlines() if l.startswith('IDLE ')]

    def test_the_date_is_gone_from_the_default_rotation(self):
        # v3.5: with no destination the cell carries only what the car itself knows - the road and the clock.
        got = self.rows(["%u 540 %u 1" % (UTC, DATE_TURN)])
        self.assertNotIn('12.18', got[0])
        self.assertIn('17:00', got[0])

    def test_the_date_carries_its_korean_weekday_with_idle_all(self):
        # v3.8: the turns are the items that are on and have something to say, in the order road, clock, date, compass, song.
        # With no place this is clock then date, so one of the two turns carries the date.
        got = self.rows(["%u 540 %u 1" % (UTC, n * 8000 + 500) for n in range(2)], all_slots=True)
        self.assertTrue(any('12.18 (금)' in r for r in got), got)

    def test_the_clock_takes_the_other_half_of_the_cycle(self):
        got = self.rows(["%u 540 %u 1" % (UTC, CLOCK_TURN)])
        self.assertIn('17:00', got[0])
        self.assertNotIn('12.18', got[0])

    def test_the_arrow_is_the_configured_code_and_the_distance_is_empty(self):
        got = self.rows(["%u 540 %u 1" % (UTC, DATE_TURN), "%u 540 %u 7" % (UTC, DATE_TURN)])
        self.assertIn('dir=1', got[0])
        self.assertIn('dir=7', got[1])
        for row in got:
            self.assertIn("dist=[ ]", row)   # v2.8: a space, never empty - empty keeps the template 600 ft
            self.assertIn('fb=0', row)      # never the car's own road: every change must redraw

    def test_another_time_zone(self):
        got = self.rows(["%u 0 %u 1" % (UTC, CLOCK_TURN)])     # UTC
        self.assertIn('8:00', got[0])

    def test_no_clock_from_the_head_unit_yet(self):
        got = self.rows(["0 540 %u 1" % CLOCK_TURN])
        self.assertIn('IDLE [ ]', got[0])   # a blank cell, never a wrong date


if __name__ == '__main__':
    unittest.main()


class PlaceName(unittest.TestCase):
    """v2.9: the BMW navigation's own place name takes a third turn when MOST gives one."""
    @classmethod
    def setUpClass(cls):
        Idle.setUpClass.__func__(cls)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    rows = Idle.rows

    def test_the_road_and_the_clock_take_turns(self):
        # v3.5 default: two turns only, and neither of them needs CarPlay to say anything.
        got = self.rows(["%u 540 %u 1 중구 나래동" % (UTC, n * 8000 + 500) for n in range(4)])
        self.assertIn('중구 나래동', got[0])
        self.assertIn('mode=4', got[0])
        self.assertIn('17:00', got[1])
        self.assertIn('mode=1', got[1])
        self.assertIn('중구 나래동', got[2])
        self.assertIn('17:00', got[3])
        for row in got:
            self.assertNotIn('12.18', row)        # no date

    def test_the_clock_alone_when_the_navigation_gives_nothing(self):
        got = self.rows(["%u 540 %u 1 " % (UTC, n * 8000 + 500) for n in range(3)])
        for row in got:
            self.assertIn('17:00', row)           # never a blank turn where the road would have been
            self.assertNotIn('12.18', row)

    def test_the_road_alone_when_the_head_unit_has_no_clock(self):
        got = self.rows(["0 540 %u 1 중구 나래동" % (n * 8000 + 500) for n in range(2)])
        for row in got:
            self.assertIn('중구 나래동', row)
            self.assertIn('mode=4', row)

    def test_three_turns_once_a_place_is_there_with_idle_all(self):
        got = self.rows(["%u 540 %u 1 중구 나래동" % (UTC, n * 8000 + 500) for n in range(3)], all_slots=True)
        self.assertIn('중구 나래동', got[0])      # turn 0: the road the BMW navigation reports
        self.assertIn('mode=4', got[0])
        self.assertIn('17:00', got[1])            # turn 1: the clock
        self.assertIn('12.18 (금)', got[2])      # turn 2: the date
