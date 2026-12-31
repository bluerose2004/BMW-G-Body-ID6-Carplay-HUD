"""v2.7: libcpprobe.so (the HUD picture) must not ask the unit for compiler helpers it may not have: with one missing it does not load."""
import os, shutil, subprocess, unittest
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


class NoHelpers(unittest.TestCase):
    @unittest.skipUnless(shutil.which('llvm-nm'), 'llvm-nm missing')
    def test_no_float_or_long_division_helpers(self):
        out = subprocess.run(['llvm-nm', '-Du', os.path.join(HERE, 'plugin', 'libcpprobe.so')], capture_output=True, text=True, check=True).stdout
        names = [l.split()[-1] for l in out.splitlines() if l.strip()]
        self.assertTrue(names)
        self.assertEqual([n for n in names if n.startswith(('__aeabi_f', '__aeabi_d', '__aeabi_i2', '__aeabi_ui2', '__aeabi_l2', '__aeabi_uldiv', '__aeabi_ldiv'))], [])


if __name__ == '__main__':
    unittest.main()
