"""v4.2, 상허니 (2026-12-31 05:34): the usual mode's large arrow at 70 %, a row of the menu (kombi_pip_turn_small), off at the start."""
import pathlib, re, unittest
R = pathlib.Path(__file__).resolve().parent.parent
class T(unittest.TestCase):
    def test_wired(self):
        p = (R / 'src/pipon.h').read_text(); c = (R / 'src/cpm.cpp').read_text(); d = (R / 'src/pipdraw.h').read_text()
        self.assertIn('{ "kombi_pip_turn_small", &g_smallTurn }', p)
        usual = p[p.index('in.hideNext = g_noNext;'):p.index('if (arOn) {   // v2.9')]
        self.assertIn('in.smallTurn = g_smallTurn;', usual)       # in the usual mode's settings, not in the AR ones
        self.assertIn('{ "kombi_pip_turn_small", 2070, 2071,', c)
        self.assertIn('{ "kombi_pip_turn_small", false }', (R / 'src/firstset.h').read_text())
        self.assertIn('in.smallTurn && !lanesOn', d)
        opts = re.findall(r'^  (OPT_\w+)', c[c.index('enum'):], re.M)
        self.assertLess(opts.index('OPT_ARLINE'), opts.index('OPT_TURN70'))
if __name__ == '__main__': unittest.main()
