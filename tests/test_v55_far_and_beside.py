"""v5.5, 상허니: straight on until 500 m before the turn; the car beside where the HUD's red line does not cover it."""
import os, re, subprocess, tempfile, unittest
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
S = open(os.path.join(HERE, 'src/pipdraw.h')).read()
class Far(unittest.TestCase):
    def run_(self, ms):   # (metres, km/h) or metres at 40 km/h
        f = S[S.index('const int kFarM'):]; f = f[:f.index('};\n') + 3]
        ms = [m if isinstance(m, tuple) else (m, 40) for m in ms]
        with tempfile.TemporaryDirectory() as t:
            p = os.path.join(t, 'a.cpp')
            open(p, 'w').write('#include <stdio.h>\n%s\nint main() { FarOff f; int m[][2] = { %s }; bool b = true; for (auto &x : m) { putchar(f.step(b, 1, x[0], x[1]) ? 49 : 48); b = false; } }' % (f, ', '.join('{%d, %d}' % m for m in ms)))
            subprocess.check_call(['g++', '-o', os.path.join(t, 'a'), p]); return subprocess.check_output([os.path.join(t, 'a')], text=True)
    def test_500_below_50(self): self.assertEqual(self.run_([1200, 600, 510, 500, 499, 490, 100, 0]), '11110000')
    def test_1km_from_50_on(self): self.assertEqual(self.run_([(1200, 80), (1000, 50), (990, 50), (700, 80)]), '1100')
    def test_shown_it_stays_when_slower(self): self.assertEqual(self.run_([(1010, 60), (950, 60), (900, 49), (800, 10), (700, 0), (600, 30)]), '100000')
    def test_faster_shows_at_once(self): self.assertEqual(self.run_([(900, 40), (800, 49), (790, 50), (780, 45)]), '1100')
    def test_begins_near(self): self.assertEqual(self.run_([450, 300]), '00')
    def test_does_not_flicker(self): self.assertEqual(self.run_([490, 510, 490, 599, 480]), '00000')
    def test_the_next_one(self): self.assertEqual(self.run_([20, 0, 850, 700, 499]), '00110')
    def test_the_next_one_fast(self): self.assertEqual(self.run_([(900, 80), (0, 80), (1500, 80), (990, 80), (980, 30)]), '00100')
    def test_not_known(self): self.assertEqual(self.run_([-1]), '0')
if __name__ == '__main__': unittest.main()
