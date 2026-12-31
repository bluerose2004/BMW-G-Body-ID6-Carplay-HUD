"""v2.5: a new song's title in the KOMBI's street line, as hud.h shows it on the MOST cars.

The harness stubs rghook's rg_song with a scripted song, drives Output.tick against the fake KOMBI of test_kombi.py, and reads the
street out of the frames that go out: the title must appear within the tick after the song changes and be gone 5 s later, without
waiting for the 4 s that otherwise holds a new street back."""
import subprocess
import tempfile
import unittest
from pathlib import Path

from test_kombi import FakeKombi

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'src'

HARNESS = r'''
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "kombi.h"
static void out(const char *s) { printf("LOG %s\n", s); fflush(stdout); }
static void build(const char *s) { printf("BUILD %s\n", s); fflush(stdout); }
// the song rghook would report: set by the "song" command
static char g_title[128] = "", g_artist[128] = "";
static unsigned g_seq = 0, g_known = 0;
static int song(char *t, char *a, unsigned cap, unsigned *seq) {
  snprintf(t, cap, "%s", g_title); snprintf(a, cap, "%s", g_artist); *seq = g_seq; return (int)g_known;
}
// stdin: now <ms> | song <title>|<artist> | songoff <0|1> | tick <dir> <metres> <road>
int main(int argc, char **argv) {
  kombi::g_log = out;
  kombi::g_d1_build = build;   // v2.4
  kombi::g_song = song;
  static kombi::Output o; o.init();
  unsigned char ip[4] = {127, 0, 0, 1};
  o.c.init(ip, (unsigned short)atoi(argv[1]), 2000);
  unsigned now = 1000; char line[512];
  while (fgets(line, sizeof line, stdin)) {
    line[strcspn(line, "\n")] = 0;
    if (!strncmp(line, "now ", 4)) now = (unsigned)atoi(line + 4);
    else if (!strncmp(line, "songoff ", 8)) kombi::songOff() = atoi(line + 8) != 0;
    else if (!strncmp(line, "song ", 5)) {
      char *bar = strchr(line + 5, '|');
      if (bar) *bar = 0;
      snprintf(g_title, sizeof g_title, "%s", line + 5);
      snprintf(g_artist, sizeof g_artist, "%s", bar ? bar + 1 : "");
      g_seq++; g_known = 1;
      printf("SONG ok\n"); fflush(stdout);
    } else if (!strncmp(line, "tick ", 5)) {
      static kombi::Man m; memset(&m, 0, sizeof m);
      int n = 0;
      sscanf(line + 5, "%d %u %n", &m.dir, &m.metres, &n);
      snprintf(m.road, sizeof m.road, "%s", line + 5 + n);
      snprintf(m.dist, sizeof m.dist, "%u", m.metres);
      m.unit = kombi::kUnitM; m.hasStep = true; m.index = 1;
      kombi::textApply(m, 0, now);  // v2.6 (eta 0: no time turn)
      printf("ROAD [%s] song=%d\n", m.road, m.songOn ? 1 : 0); fflush(stdout);
      o.tick(true, m, now);
      printf("STATE shown=%d\n", o.shown); fflush(stdout);
    }
  }
  return 0;
}
'''


def streets(reqs):
    """every street (TextResource 0x0003, model 3) in the frames, in order"""
    found = []
    for r in reqs:
        b = r['body']
        if r['method'] != 0x0003 or len(b) < 9 or b[8] != 3:
            continue
        i = b.find(b'\xfe\xff')
        if i < 0:
            continue
        s = b[i + 2:]
        end = s.find(b'\x00\x00')
        if end >= 0:
            s = s[:end]
        try:
            found.append(s.decode('utf-16-be'))
        except Exception:
            pass
    return found


class Song(unittest.TestCase):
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

    def run_lines(self, lines):
        k = FakeKombi()
        try:
            p = subprocess.run([str(self.exe), str(k.port)], input="\n".join(lines) + "\n",
                               capture_output=True, text=True, timeout=60)
            return p.stdout, k.take()
        finally:
            k.close()

    def test_new_song_goes_into_the_street_then_leaves(self):
        outp, reqs = self.run_lines([
            "tick 7 400 올림픽대로",            # the route starts; the song count is only noted here
            "now 2000", "song Hey|Joe",
            "tick 7 380 올림픽대로",            # within 4 s of the graph: the song must still go out
            "now 4000", "tick 7 300 올림픽대로",  # still inside the 5 s
            "now 7500", "tick 7 200 올림픽대로",  # past it: the street again
        ])
        got = streets(reqs)
        self.assertIn("♬ Hey - Joe", got, "the song never went out: %r\n%s" % (got, outp))
        self.assertEqual(got[-1], "올림픽대로", "the street did not come back: %r\n%s" % (got, outp))

    def test_the_song_already_playing_at_the_start_is_not_shown(self):
        outp, reqs = self.run_lines([
            "song Already Playing|Someone",   # before the first tick: only noted, never shown
            "tick 7 400 올림픽대로",
            "now 3000", "tick 7 300 올림픽대로",
        ])
        self.assertFalse(any("Already Playing" in s for s in streets(reqs)), outp)

    def test_brackets_are_dropped(self):
        outp, _ = self.run_lines([
            "tick 7 400 올림픽대로",
            "now 2000", "song Shape of You (Feat. Nobody)|Someone (Remix)",
            "tick 7 380 올림픽대로",
        ])
        line = [l for l in outp.splitlines() if l.startswith("ROAD ") and "Shape" in l]
        self.assertTrue(line, outp)
        self.assertNotIn("Feat", line[0])
        self.assertNotIn("Remix", line[0])

    def test_a_long_line_drops_the_artist(self):
        """The HUD cuts a text at its edge and the KOMBI cannot scroll: the artist goes before the title is cut."""
        outp, _ = self.run_lines([
            "tick 7 400 올림픽대로",
            "now 2000", "song Die With A Smile|Lady Gaga",
            "tick 7 380 올림픽대로",
        ])
        line = [l for l in outp.splitlines() if l.startswith("ROAD [\u266c")]
        self.assertTrue(line, outp)
        self.assertNotIn("Lady Gaga", line[0])
        self.assertIn("Die With A", line[0])

    def test_the_build_line_carries_every_decision(self):
        """v2.4: one line a maneuver, so a drive's log alone can judge v2.1 - v2.4."""
        outp, _ = self.run_lines([
            "tick 7 400 올림픽대로",
            "now 2000", "song Hey|Joe",
            "tick 7 380 올림픽대로",
        ])
        lines = [l for l in outp.splitlines() if l.startswith("BUILD ")]
        self.assertTrue(lines, outp)
        last = lines[-1]
        for want in ("dir=7", "song=1", "bar=", "off(song/time/bar)=000"):
            self.assertIn(want, last, last)
        self.assertIn("street=[\u266c Hey - Joe]", last)

    def test_the_distance_bar_fills_as_the_turn_comes_closer(self):
        """v2.5: model 29's body[22], 0 to 100 per cent. The template leaves it hidden (255)."""
        lines = ["tick 7 400 올림픽대로"]
        for n, d in ((2000, 300), (6000, 100)):   # a few ticks each: a change on the same maneuver waits for kManTicks
            lines.append("now %d" % n)
            lines += ["tick 7 %d 올림픽대로" % d] * 5
        outp, reqs = self.run_lines(lines)
        bars = [r['body'][22] for r in reqs
                if r['method'] == 0x000A and len(r['body']) > 22 and r['body'][8] == 29
                and (int.from_bytes(r['body'][4:8], 'big') & 0xFFFFFF) == 0]
        self.assertTrue(bars, outp)
        self.assertEqual(bars[0], 0, bars)
        self.assertIn(25, bars, bars)
        self.assertIn(75, bars, bars)

    def test_switch_off(self):
        outp, reqs = self.run_lines([
            "songoff 1",
            "tick 7 400 올림픽대로",
            "now 2000", "song Die With A Smile|Lady Gaga",
            "tick 7 380 올림픽대로",
        ])
        self.assertFalse(any("Die With A Smile" in s for s in streets(reqs)), outp)


if __name__ == '__main__':
    unittest.main()


class SongTurn(unittest.TestCase):
    """v3.0: the song has a turn of its own, not only the five seconds after a track change."""

    def test_song_now_builds_a_line_from_whatever_is_playing(self):
        src = Path(tempfile.mkdtemp()) / 'h.cpp'
        src.write_text(r'''
#include <cstdio>
#include <cstring>
#include "kombi.h"
static void out(const char *s) { printf("LOG %s\n", s); fflush(stdout); }
static const char *g_t = "", *g_a = "";
static int fakeSong(char *t, char *a, unsigned cap, unsigned *seq) {
  snprintf(t, cap, "%s", g_t); snprintf(a, cap, "%s", g_a); *seq = 1;
  return g_t[0] ? 1 : 0;
}
int main(void) {
  kombi::g_log = out; kombi::g_song = fakeSong;
  char o[96];
  g_t = "Hey"; g_a = "Jo";
  printf("A [%s]\n", kombi::songNow(o, sizeof o) ? o : "(none)");
  g_t = "A Very Long Title That Will Not Fit In The Cell"; g_a = "Someone";
  printf("B [%s]\n", kombi::songNow(o, sizeof o) ? o : "(none)");
  g_t = ""; g_a = "";
  printf("C [%s]\n", kombi::songNow(o, sizeof o) ? o : "(none)");
  kombi::songOff() = true; g_t = "Hey";
  printf("D [%s]\n", kombi::songNow(o, sizeof o) ? o : "(none)");
  return 0;
}
''')
        exe = src.parent / 'h'
        subprocess.run(['c++', '-std=c++11', '-w', '-DKOMBI_HOST', '-I', str(SRC), '-o', str(exe), str(src)], check=True)
        r = subprocess.run([str(exe)], capture_output=True, text=True, timeout=60)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        rows = {l[0]: l[2:].strip() for l in r.stdout.splitlines() if l[:1] in 'ABCD' and l[1:2] == ' '}
        self.assertIn('Hey', rows['A'])
        self.assertIn('Jo', rows['A'])               # it fits, so the artist stays
        self.assertNotIn('Someone', rows['B'])       # too wide: the artist drops first
        self.assertEqual(rows['C'], '[(none)]')      # nothing playing
        self.assertEqual(rows['D'], '[(none)]')      # kombi_song_off
