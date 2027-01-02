"""v4.4, 상허니 (2027-01-01 15:16 "회색글씨를 흰색으로 바꾸는 설정을 넣어줘")."""
import re, unittest
import xml.etree.ElementTree as ET
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent


class T(unittest.TestCase):
    def test_wired(self):
        c = (ROOT / 'src/cpm.cpp').read_text(); self.assertRegex(c, r'"kombi_white_text", 2230, 2231, "[^"]+", false \}'); self.assertIn('return toggle(OPT_WHITE)', c)
        self.assertIn('{ "kombi_white_text", &pipdraw::g_whiteText }', (ROOT / 'src/pipon.h').read_text())

    def test_menu(self):
        for f in ('CarPlayMenu.xml', 'CarPlayMenu-hud.xml', 'CarPlayMenu-tests.xml', 'CarPlayMenu-hud-tests.xml'):
            r = ET.parse(ROOT / 'plugin' / f).getroot(); rows = [x.get('action') for x in r.find(".//hmiState[@id='1901']/components")]
            self.assertEqual(rows[rows.index('628') + 1], '2230', f)
            for i in ('2230', '2231', '2232', '2234', '2235', '2237'): self.assertEqual(len([1 for e in r.iter() if e.get('id') == i]), 1, f + i)

    def test_sport_and_parking_keep_their_grey(self):
        s = (ROOT / 'src/pipdraw.h').read_text()
        for n in ('drawReverse', 'sportGauges', 'drawPlus'):
            i = s.index('inline void %s(' % n); self.assertNotIn('grey(', s[i:s.index('\n}\n', i)], n)


if __name__ == '__main__': unittest.main()
