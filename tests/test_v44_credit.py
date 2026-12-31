"""v4.4, 상허니 (2027-01-01 07:05): OpenStreetMap's credit, 5 s in the road's place once after the start, and the licence in the menu."""
import re, subprocess, tempfile, unittest
import xml.etree.ElementTree as ET
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent


def shown(engine, seen_from=0, seen_to=10**9, file=True, start=1000, end=100000):
    """The times (ms after the start) with the credit in the picture; a picture has room for it from seen_from to seen_to."""
    with tempfile.TemporaryDirectory() as d:
        Path(d, 'a.cpp').write_text('''#include <stdint.h>
#include <string.h>
#include <stdio.h>
typedef uint32_t u32; typedef uint8_t u8;
#include "piprules.h"
int main() { piprules::Credit c; const u32 t0 = %du; if (%d) c.begin(t0);
  for (u32 t = 0; t < %du; t += 100) { const bool w = c.wants(t0 + t, t >= %du), room = t >= %du && t < %du; if (w && room) { printf("%%u ", t); c.shown(t0 + t); } } }'''
            % (start, file, end, engine, seen_from, seen_to))
        subprocess.run(['clang++', '-std=c++11', '-w', '-I', str(ROOT / 'src'), '-o', d + '/a', d + '/a.cpp'], check=True)
        return [int(x) for x in subprocess.run([d + '/a'], capture_output=True, text=True, timeout=60).stdout.split()]


class T(unittest.TestCase):
    def test_five_seconds_once(self): r = shown(3000); self.assertEqual((r[0], r[-1], len(r)), (3000, 7900, 50))
    def test_waits_for_room(self): r = shown(3000, seen_from=20000); self.assertEqual((r[0], r[-1]), (20000, 24900))
    def test_revs_unknown(self): r = shown(10**9); self.assertEqual((r[0], r[-1]), (60000, 64900))
    def test_no_map_no_credit(self): self.assertEqual(shown(0, file=False), [])
    def test_the_clock_runs_over(self): r = shown(3000, start=4294963000); self.assertEqual((r[0], r[-1]), (3000, 7900))
    def test_wired(self):
        s = (ROOT / 'src/pipon.h').read_text()
        for x in ('g_credit.begin(', 'g_credit.wants(', 'g_credit.shown('): self.assertEqual(s.count(x), 1, x)

    def test_menu(self):
        t = {}; src = (ROOT / 'src/texts.py').read_text()
        for x in ("359: '지도 자료 정보'", "359: 'Map data information'"): self.assertIn(x, src)
        self.assertEqual(len(re.findall(r"360: '.*© OpenStreetMap contributors.*ODbL.*openstreetmap\.org/copyright", src)), 2)
        for f in ('CarPlayMenu.xml', 'CarPlayMenu-hud.xml', 'CarPlayMenu-tests.xml', 'CarPlayMenu-hud-tests.xml'):
            r = ET.parse(ROOT / 'plugin' / f).getroot()
            rows = [c.get('action') for c in r.find(".//hmiState[@id='1901']/components")]; self.assertEqual(rows[-3:], ['2220', '2200', '2030'], f)
            for i, n in (('raAction', '2220'), ('raBoolModel', '2221'), ('textIdModel', '2222'), ('raPreviewModel', '2224'), ('textIdModel', '2227'), ('hmiState', '2225')):
                self.assertEqual(len(r.findall(".//%s[@id='%s']" % (i, n))), 1, f + n)
        c = (ROOT / 'src/cpm.cpp').read_text(); self.assertIn('self->addHandler(usb::kActMapInfo, d);', c); self.assertIn('self->updateModel(usb::kModelMapInfo, false);', c)


if __name__ == '__main__': unittest.main()
