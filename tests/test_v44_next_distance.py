"""상허니 (2027-01-02 07:22): "다음" tells the metres from this turn to the next one, as TMAP's own list, not from the car."""
import unittest
from pathlib import Path
S = (Path(__file__).resolve().parent.parent / 'src/pipon.h').read_text()


class T(unittest.TestCase):
    def test_from_this_turn(self): self.assertIn('in.thenM = (int)g.nstep > 0 ? (int)g.nstep : 0;', S); self.assertNotIn('ro.dist + g.nstep', S)


if __name__ == '__main__': unittest.main()
