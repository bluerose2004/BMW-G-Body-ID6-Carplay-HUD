"""v4.7, 상허니: the settings a new install starts with, and that a car's own stay (src/firstset.h)."""
import os, re, subprocess, tempfile, unittest
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = '''#include <stdio.h>
#include <set>
#include <string>
#include "%s/src/firstset.h"
int main(int c, char **v) { std::set<std::string> s; for (int i = 2; i < c; i++) s.insert(v[i]);
  int r = firstset::first(v[1][0] == '1', [&](const char *f) { return s.count(f) > 0; }, [&](const char *f) { s.insert(f); });
  printf("%%d\\n", r); for (auto &x : s) puts(x.c_str()); }
'''
class First(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.t = tempfile.TemporaryDirectory(); p = os.path.join(cls.t.name, 'a.cpp'); open(p, 'w').write(SRC % HERE)
        cls.b = os.path.join(cls.t.name, 'a'); subprocess.check_call(['g++', '-std=c++14', '-o', cls.b, p])
    @classmethod
    def tearDownClass(cls): cls.t.cleanup()
    def run_(self, before, *files):
        o = subprocess.check_output([self.b, '01'[before], *files], text=True).split(); return int(o[0]), set(o[1:])
    def test_new_install(self):
        r, s = self.run_(False)
        self.assertEqual(r, 2)
        for f in ('kombi_park_usual', 'kombi_ar_road_off', 'kombi_ar_tilt_10', 'kombi_pip_ar', 'kombi_idle_ar', 'kombi_pip_limit_test', 'kombi_ar_turn_on', 'kombi_lanes_below', 'kombi_set_v36'): self.assertIn(f, s)
        for f in ('kombi_park_ar', 'kombi_voice', 'kombi_pip_bmw_first', 'kombi_ar_tilt_20', 'kombi_pip_lanes_off'): self.assertNotIn(f, s)
    def test_a_car_with_settings_is_left_alone(self):
        own = {'kombi_set_v36', 'kombi_debug_auto', 'kombi_park_ar', 'kombi_voice', 'kombi_pip_bmw_first', 'kombi_ar_tilt_20'}
        self.assertEqual(self.run_(True, *own), (0, own))
        own = {'kombi_set_v36', 'kombi_debug_auto'}                       # 15 degrees, the street name on: no files, and it stays so
        self.assertEqual(self.run_(True, *own), (0, own))
    def test_an_older_car_keeps_its_own(self):
        own = {'kombi_debug_auto', 'kombi_pip_ar', 'kombi_park_ar', 'kombi_pip_song_off', 'kombi_voice'}
        r, s = self.run_(True, *own)
        self.assertEqual((r, s), (1, own | {'kombi_ar_tilt_10', 'kombi_set_v36'}))
        self.assertIn('kombi_ar_tilt_0', self.run_(True, *own, 'kombi_ar_tilt_0')[1]); self.assertNotIn('kombi_ar_tilt_10', self.run_(True, *own, 'kombi_ar_tilt_0')[1])
    def test_lanes_off_in_the_car_stays_off(self):   # v6.9: the new start value is for new installs only
        self.assertNotIn('kombi_lanes_below', self.run_(True, 'kombi_set_v36', 'kombi_pip_ar')[1]); self.assertNotIn('kombi_lanes_below', self.run_(True, 'kombi_pip_ar')[1])
    def test_chosen_before_a_new_install(self):
        s = self.run_(False, 'kombi_park_ar', 'kombi_ar_turn_off', 'kombi_ar_tilt_0', 'kombi_pip_song_off', 'kombi_voice')[1]
        self.assertNotIn('kombi_park_usual', s); self.assertNotIn('kombi_ar_turn_on', s); self.assertNotIn('kombi_ar_tilt_10', s)
        self.assertIn('kombi_pip_song_off', s); self.assertIn('kombi_voice', s)
    def test_the_files_are_the_menu_s(self):
        cpm = open(os.path.join(HERE, 'src/cpm.cpp')).read() + open(os.path.join(HERE, 'src/pipon.h')).read()
        for f in re.findall(r'"((?:kombi|debug|hud)_\w+)"', open(os.path.join(HERE, 'src/firstset.h')).read()):
            if f != 'kombi_set_v36': self.assertTrue(f in cpm, f)
if __name__ == '__main__': unittest.main()
