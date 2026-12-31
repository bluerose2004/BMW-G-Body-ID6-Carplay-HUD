"""v3.8, 상허니: the camera's distance ahead by the turn's metres (src/camlead.h)."""
import os, subprocess, tempfile, unittest
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
def run(steps):
    b = ''.join('{ char s[16] = "%s"; c.step(s, %d); puts(s); }\n' % x for x in steps)
    with tempfile.TemporaryDirectory() as d:
        p = os.path.join(d, 'a.cpp')
        open(p, 'w').write('#include <stdio.h>\n#include "%s/src/camlead.h"\nint main() { CamLead c; c.reset();\n%s}\n' % (HERE, b))
        subprocess.check_call(['g++', '-fsanitize=address,undefined', '-o', os.path.join(d, 'a'), p])
        return subprocess.check_output([os.path.join(d, 'a')], text=True).splitlines()
class CameraLead(unittest.TestCase):
    def test_all(self):
        self.assertEqual(run([('600m', 20), ('100m', 20), ('30m', 20), ('20m', 20), ('10m', 20)]), ['580m', '80m', '10m', '0m', '0m'])
        self.assertEqual(run([('600m', 0), ('90m', 0), ('10m', 0)]), ['600m', '90m', '10m'])                    # off, or 30 km/h and less
        self.assertEqual(run([('100m', 20), ('90m', 13), ('80m', 2), ('70m', 0), ('400m', 0)]), ['80m', '70m', '70m', '70m', '400m'])  # braking: never up
        self.assertEqual(run([('1.2km', 20), ('', 20), ('1000m', 20), ('90 m', 20)]), ['1.2km', '', '980m', '70 m'])
if __name__ == '__main__':
    unittest.main()
