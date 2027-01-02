"""v4.5, 상허니 (2027-01-02 21:21 "회색 글씨 흰색으로 옵션이 선택 안됨. 설정 메뉴에 있는거 다 테스트 해봐"): every row of both menus has its handler. The row
2230 had none in the HUD-only menu (inHudMenu ended at the last option but one), so that pressing it did nothing. Here the built programs themselves are
pressed, row by row (tools/menu_run.py, needs unicorn and pyelftools); without those the source alone is looked at."""
import re, sys, unittest
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'tools'))
WANT = {151: "copy", 155: "update", 196: "reboot", 2210: "back", 2050: "off", 2040: "remove"}


class T(unittest.TestCase):
    def test_source(self):
        c = (ROOT / 'src/cpm.cpp').read_text(); f = c[c.index('inline bool inHudMenu'):]; self.assertIn('i >= OPT_IDLE;', f[:f.index('\n}')])

    def test_every_setting_is_read(self):
        c = (ROOT / 'src/cpm.cpp').read_text(); out = ''.join((ROOT / 'src' / n).read_text() for n in ('pipon.h', 'rgkombi.cpp', 'rghook.c', 'probe.cpp', 'rghud.cpp', 'kombi.h', 'hud.h')) + (ROOT / 'plugin/boot.sh').read_text()
        x = (ROOT / 'plugin/CarPlayMenu-hud.xml').read_text(); n = 0
        for name, act in re.findall(r'\{ "(\w+)", (\d+), \d+, "', c):
            if f'action="{act}"' in x: n += 1; self.assertIn(name, out, name)
        self.assertGreater(n, 35)

    def test_pressed(self):
        try: import menu_run as m
        except ImportError: self.skipTest('unicorn or pyelftools not there')
        run = {151, 155, 196, 207, 2220, 2210, 2050, 2040}
        for x in ('-hud', ''):
            so = ROOT / f'plugin/libCarPlayMenu{x}.so'; car = m.Car(so); seen = 0
            for kind, name, act, model, _ in m.rows(ROOT / f'plugin/CarPlayMenu{x}.xml'):
                self.assertIn(act, car.actions, name)
                if act in run or act == 5: continue        # 5: full screen needs the car's own programs
                a = car.models[model]; car.press(act); b = car.models[model]
                self.assertEqual(m.Car(so, car.fs).models[model], b, name + ' after a restart'); seen += 1
                if kind == 'checkbox': self.assertNotEqual(a, b, name); car.press(act); self.assertEqual(car.models[model], a, name)
                else: self.assertTrue(b, name)
            self.assertGreater(seen, 50)
            self.assertEqual({a: m.Car(so).work(a) for a in (151, 155, 196, 2210, 2050, 2040)}, WANT)


if __name__ == '__main__': unittest.main()
