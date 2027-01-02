"""상허니 (2027-01-01 15:21): the arrival's sign stood at the end of the AR way 7.4 km before it, with the lanes known."""
import unittest
from pathlib import Path
S = (Path(__file__).resolve().parent.parent / 'src/pipdraw.h').read_text()


class T(unittest.TestCase):
    def test_sign_only_near(self):
        self.assertIn('const int stopM = p.turn == T_ARRIVE ? kArBendM : kArMarkM;', S); self.assertIn('p.turn != T_NONE && m >= 0 && m < stopM;', S); self.assertIn('kArBendM = 300, kArMarkM = 1000', S)


if __name__ == '__main__': unittest.main()
