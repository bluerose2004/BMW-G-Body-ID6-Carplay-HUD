"""v3.1: the car's own GPS speed, parsed out of the NMEA it sends the iPhone (message 0xfffb).

$GPRMC's seventh field is the speed over ground in knots, and only a sentence whose status field is A counts. The KOMBI worker
uses it to leave a parked car's windscreen alone.
"""
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'src'

HARNESS = r'''
#include <stdio.h>
#include <string.h>
#define main rghook_main
#include "rghook.c"
#undef main
int main(void) {
  struct { const char *s; } k[] = {
    {"$GPRMC,083253.0,A,3619.262042,N,12723.293168,E,0.0,0.0,181226,,,A*6B"},
    {"$GPRMC,083254.0,A,3619.262042,N,12723.293168,E,54.0,131.2,181226,,,A*6B"},
    {"$GPRMC,083255.0,V,3619.262042,N,12723.293168,E,99.9,0.0,181226,,,N*6B"},
    {"$GPGGA,083256.0,3619.262042,N,12723.293168,E,2,05,1.1,"},
  };
  for (unsigned i = 0; i < sizeof k / sizeof k[0]; i++) {
    nmea_speed((const u8 *)k[i].s, (u32)strlen(k[i].s));
    printf("%u %u\n", i, spd_kmh10);
  }
  return 0;
}
'''


class Speed(unittest.TestCase):
    def test_knots_become_tenths_of_kmh_and_only_valid_fixes_count(self):
        tmp = tempfile.TemporaryDirectory()
        src = Path(tmp.name) / 'h.c'
        src.write_text(HARNESS)
        exe = Path(tmp.name) / 'h'
        subprocess.run(['gcc', '-w', '-I', str(SRC), '-o', str(exe), str(src)], check=True)
        r = subprocess.run([str(exe)], capture_output=True, text=True, timeout=60)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        got = dict(l.split() for l in r.stdout.splitlines() if l.strip())
        self.assertEqual(got['0'], '0')       # standing still
        self.assertEqual(got['1'], '1000')    # 54.0 knots = 100.0 km/h
        self.assertEqual(got['2'], '1000')    # status V: not a fix, the last one is left alone
        self.assertEqual(got['3'], '1000')    # another sentence: ignored
        tmp.cleanup()


if __name__ == '__main__':
    unittest.main()
