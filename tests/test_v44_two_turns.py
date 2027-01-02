"""상허니 (2027-01-02 13:27 "미니맵 안내 품질 높여"): a turn soon after a turn: the way goes on through both; a map is there after two looks that agree."""
import ctypes, subprocess, sys, tempfile, unittest
from pathlib import Path
R = Path(__file__).resolve().parents[1]; sys.path.insert(0, str(Path(__file__).resolve().parent)); import test_v43_minimap as M


class T(unittest.TestCase):
    def test_through_both(self):
        with tempfile.TemporaryDirectory() as d:
            (Path(d) / 'm.cpp').write_text(M.SRC); subprocess.run(['clang++', '-O1', '-w', '-std=c++17', '-shared', '-fPIC', '-I', str(R), '-o', d + '/m.so', d + '/m.cpp'], check=True); w = M.world(d + '/s.bin')
            def go(nw, ns):
                L = ctypes.CDLL(d + '/m.so'); self.assertEqual(L.init((d + '/s.bin').encode()), 1); o = (ctypes.c_int * 8)()
                for t in range(100):                                                    # 10 m/s north, right at y = 200, it is 40 m before it at the end
                    y = -40 + t * 2
                    if t % 2 == 0: L.fix(*w(1, y), 100000 + t * 200)
                    r = L.step(1, 90, 200 - y, nw, ns, 3000, 0, 1, 1, 1000, 100000 + t * 200, o)
                return r, o[4] / 10, o[5] / 10
            r, x, y = go(0, -1); self.assertEqual(r, 2); self.assertLess(abs(x - 90), 20); self.assertLess(abs(y - 42), 20)
            r, x, y = go(-90, 100); self.assertEqual(r, 2); self.assertLess(abs(x - 100), 20); self.assertGreater(y, 95)      # right, then left after 100 m: on to the north
            r, x, y = go(90, 100); self.assertEqual(r, 2); self.assertLess(abs(x - 100), 20); self.assertLess(y, -10)          # right and right again: back to the south


if __name__ == '__main__': unittest.main()
