"""v4.3, 상허니 (2026-12-31 17:17..17:23): no street that passes a square without an end in it; the camera's place on the map."""
import struct, subprocess, tempfile, unittest
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]


class Far(unittest.TestCase):
    def test_every_piece_in_the_squares_of_its_ends(self):
        b = (ROOT / 'plugin/roadkind.bin').read_bytes(); at = b.index(b'STR2'); n = struct.unpack('<I', b[at + 4:at + 8])[0]
        ix = struct.unpack('<%dI' % (2 * n + 2), b[at + 8:at + 16 + 8 * n]); seen = 0
        for i in range(0, n, 23):
            y, x, o, e = ix[2 * i] >> 16, ix[2 * i] & 0xffff, ix[2 * i + 1], ix[2 * i + 3]
            while o + 6 <= e:
                w = struct.unpack('<I', b[o:o + 4])[0]; m = w >> 27; u, v = (x << 11) + (w & 2047), (y << 11) + (w >> 11 & 2047); q = [(u >> 11, v >> 11)]
                for k in range(m):
                    dx, dy = struct.unpack('bb', b[o + 4 + 2 * k:o + 6 + 2 * k]); u += dx; v += dy; q.append((u >> 11, v >> 11))
                self.assertTrue(set(q) <= {q[0], q[-1]}, (x, y)); seen += 1; o += 4 + 2 * m
        self.assertGreater(seen, 50000)

    def test_the_camera_stands_still(self):
        with tempfile.TemporaryDirectory() as d:
            c = Path(d) / 'a.cpp'
            c.write_text("""#include <stdint.h>
#include <string.h>
#include <stdio.h>
typedef uint32_t u32; typedef uint8_t u8;
#include "piprules.h"
int main() { piprules::CamAt a; int worst = 0; char s[16];
  for (int t = 0; t < 40000; t += 100) { const int left = 1140 - t * 27 / 1000; if (left < 0) break; const int shown = left > 20 ? left - 20 : 0;
    if (shown >= 1000) snprintf(s, sizeof s, "%d.%d km", shown / 1000, shown / 100 % 10); else snprintf(s, sizeof s, "%d m", shown / 10 * 10);
    const int g = a.at(5000 + t, s, 20, 2700), e = g > left ? g - left : left - g; if (t > 6000 && e > worst) worst = e; }
  printf("%d %d %d\\n", worst, a.at(50000, 0, 20, 0), a.at(50100, "x", 20, 0)); }""")
            subprocess.run(['clang++', '-std=c++11', '-w', '-I', str(ROOT / 'src'), '-o', d + '/a', str(c)], check=True)
            w, n, x = map(int, subprocess.run([d + '/a'], capture_output=True, text=True).stdout.split())
        self.assertLess(w, 25); self.assertEqual((n, x), (-1, -1))


if __name__ == '__main__':
    unittest.main()
