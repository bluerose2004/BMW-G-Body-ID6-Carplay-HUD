"""v4.3 (car 2026-12-31 15:26): the iPhone's first short session left its arrows' mark, our PiP had opened, and the next session's cancel took the
guidance away under it. While the PiP lives nobody cancels: the PiP is told to start its route again."""
import subprocess, sys, tempfile, threading, time, unittest
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import test_rgkombi, test_kombi

ROOT = Path(__file__).resolve().parents[1]


class Alive:
    """the PiP's file, written anew several times a second"""
    def __init__(self, path):
        self.path, self.on = Path(path), True
        self.path.write_text('%-11d\n' % self.now())
        self.t = threading.Thread(target=self.run, daemon=True); self.t.start()

    @staticmethod
    def now():
        return int(time.clock_gettime(time.CLOCK_MONOTONIC) * 1000) & 0xffffffff

    def run(self):
        while self.on:
            with open(self.path, 'r+') as f: f.write('%-11d\n' % self.now())
            time.sleep(0.1)

    def stop(self):
        self.on = False; self.t.join()


class Worker(test_rgkombi.RgKombi):
    pass


for n in list(dir(Worker)):   # only this file's tests, the harness from there
    if n.startswith('test_'): setattr(Worker, n, None)


def worker_keeps(self):
    import os
    a = Alive(self.dir / 'alive'); self.addCleanup(a.stop)
    os.environ['RGHOOK_PIP_ALIVE'] = str(self.dir / 'alive'); self.addCleanup(os.environ.pop, 'RGHOOK_PIP_ALIVE', None)
    self.marker.write_text('4242\n')
    self.start()
    self.msg(0x5202, test_rgkombi.maneuver(0, 1, 'Main Street'))
    self.msg(0x5201, test_rgkombi.update())
    time.sleep(2)
    self.assertEqual(self.k.take(), [])                       # not one frame: the HUD is the PiP's
    self.assertFalse(self.marker.exists())
    self.assertIn('no cancel, its route start follows', self.logtext())


Worker.test_worker_keeps_the_pip = worker_keeps


class Watcher(test_kombi.ProbeTest):
    pass


for n in list(dir(Watcher)):
    if n.startswith('test_'): setattr(Watcher, n, None)


def watcher_keeps(self):
    f = Path(self.tmp.name) / 'alive'
    a = Alive(f)
    self.marker.write_text('5555\n')
    self.run_probe(CPM_CLEAR='5555', CPM_PIP_ALIVE=str(f))
    self.assertEqual(self.k.take(), [])
    self.assertTrue(self.marker.exists())                      # the PiP takes it
    a.stop()                                                   # a PiP that ended: its old file stands still, cleared as before
    self.run_probe(CPM_CLEAR='5555', CPM_PIP_ALIVE=str(f))
    self.assertEqual([r['session'] for r in self.k.take()], list(range(400, 406)))
    self.assertFalse(self.marker.exists())


Watcher.test_watcher_keeps_the_pip = watcher_keeps


class Rule(unittest.TestCase):
    def test_mark_that_stays(self):
        with tempfile.TemporaryDirectory() as d:
            c = Path(d) / 'a.cpp'
            c.write_text('''#include <stdint.h>
#include <string.h>
#include <stdio.h>
typedef uint32_t u32; typedef uint8_t u8;
#include "piprules.h"
int main() { piprules::LeftArrow l; int fired = 0, first = 0;
  for (u32 t = 1000; t < 20000; t += 100) if (l.look(t)) { bool there = (t < 1900) || (t >= 6000 && !fired); if (l.step(t, there)) { fired++; first = t; } }
  printf("%d %d\\n", fired, first); }''')
            subprocess.run(['clang++', '-std=c++11', '-w', '-I', str(ROOT / 'src'), '-o', d + '/a', str(c)], check=True)
            out = subprocess.run([d + '/a'], capture_output=True, text=True).stdout.split()
        self.assertEqual(out[0], '1'); self.assertTrue(8000 <= int(out[1]) <= 9100, out)


if __name__ == '__main__':
    unittest.main()
