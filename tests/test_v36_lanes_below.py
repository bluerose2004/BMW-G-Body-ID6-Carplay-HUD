"""v3.6, 상허니: the lanes under our picture (src/pipbelow.h): the frames of one update, and when a row goes out."""
import os, subprocess, tempfile, unittest
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = r'''
#include <stdio.h>
#include <string.h>
#include "pip.h"
#include "pipbelow.h"
int main() {
  int take[8] = {1, 0, 0}, na[8] = {2, 1, 1}, dir[8][3] = {{-90, 0}, {0}, {90}};
  kombi::Lanes l, z; memset(&z, 0, sizeof z);
  pipbelow::row(l, 3, take, dir, na);
  for (int pass = 0; pass < 2; pass++) {
    bool ok = pipbelow::update(pass ? z : l, 0xC8, [](unsigned i, unsigned char *b, unsigned &n, unsigned short &m) { return pip::graphFrame(i, 0xC8, b, n, m); },
      [&](unsigned short m, const unsigned char *b, unsigned n) { printf("%02x", m); if (m == 16) { printf(":"); for (unsigned k = 26; k < 35; k++) printf("%02x", b[k]); } if (m == 10 && b[8] == 15) printf(":%d:%u", b[33], pip::get32(b + 54) / 4); printf(" "); return n <= 512; });
    puts(ok ? "ok" : "no");
  }
  puts(pipbelow::update(l, 0xC8, [](unsigned i, unsigned char *b, unsigned &n, unsigned short &m) { return pip::graphFrame(i, 0xC8, b, n, m); },
       [](unsigned short m, const unsigned char *, unsigned) { return m != 16; }) ? "ok" : "refused");
  pipbelow::Pace p; p.reset();
  for (unsigned t = 1000; t < 30000; t += 100) {
    const kombi::Lanes &w = t < 3000 ? z : t < 10000 ? l : t < 11000 ? z : t < 15000 ? l : (t / 300) % 2 && t < 20000 ? l : z;
    if (p.due(t, w)) { p.took(t, w); printf("%u/%u ", t, w.n); }
  }
  puts("");
}
'''
class Below(unittest.TestCase):
    def test_frames_and_pace(self):
        with tempfile.TemporaryDirectory() as d:
            c = os.path.join(d, 'a.cpp'); open(c, 'w').write(SRC)
            subprocess.check_call(['g++', '-std=c++14', '-w', '-DPIP_HOST', '-DKOMBI_HOST', '-I' + os.path.join(HERE, 'src'), '-o', os.path.join(d, 'a'), c])
            o = subprocess.check_output([os.path.join(d, 'a')], text=True).splitlines()
        self.assertEqual(o[0], '03 0e 0a 0b 0a 10:010101000000010600 0a:0:1 0c 04 09 09 ok')   # the first lane: to take, of straight + left the one to drive alone (left, 2027-01-02); no arrow of its own
        self.assertEqual(o[1], '03 0e 0a 0b 0a 0a:0:0 0c 04 09 09 ok')                          # no row: named no more
        self.assertEqual(o[2], 'refused')
        self.assertEqual(o[3].split(), ['4000/3', '22300/0'])   # one row; a gap of 1 s and a flicker send nothing; it goes 2.5 s after it went
    def test_off_unless_chosen(self):
        s = open(os.path.join(HERE, 'src/cpm.cpp'), encoding='utf-8').read()
        self.assertRegex(s, r'"kombi_lanes_below", 2012, 2013, "[^"]+", false \}')
if __name__ == '__main__':
    unittest.main()
