"""v5.0, 상허니: the steering wheel's angle is wanted in any AR mode, and on a route with none (cpm.cpp routeLook)."""
import os, subprocess, tempfile, unittest
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
def run(state, ar=0):
    s = open(os.path.join(HERE, 'src/cpm.cpp')).read(); f = s[s.index('bool g_stRoute;'):s.index('void steerAsk() {')]
    with tempfile.TemporaryDirectory() as t:
        st = os.path.join(t, 'state')
        if state is not None: open(st, 'w').write(state)
        p = os.path.join(t, 'a.cpp'); f = f.replace('/dev/shmem/cpa-pip.state', st)
        open(p, 'w').write('#include <stdio.h>\n#include <fcntl.h>\n#include <unistd.h>\nbool arAny() { return %d; }\n%s\nint main() { g_stRoute = true; routeLook(); printf("%%d", (int)steerWanted()); }' % (ar, f))
        subprocess.check_call(['g++', '-o', os.path.join(t, 'a'), p]); return subprocess.check_output([os.path.join(t, 'a')], text=True)
class Steer(unittest.TestCase):
    def test_all(self):
        self.assertEqual(run('bmw=0\nfnav=0\nhave=1\nknown=1\ntype=2\nangle=0\nside=0\ndist=300\nunits=0\n' * 3), '1')
        self.assertEqual(run('bmw=0\nfnav=0\nhave=0\nknown=0\ntype=0\n'), '0'); self.assertEqual(run(None), '0'); self.assertEqual(run(''), '0')
        self.assertEqual(run('bmw=0\nfnav=0\nhave='), '0'); self.assertEqual(run(None, 1), '1')
if __name__ == '__main__': unittest.main()
