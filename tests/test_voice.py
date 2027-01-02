"""v2.3: the CarPlay voice without a destination. src/voice.h on a made-up ARM program (no BMW file here): the branch is found whatever the
registers, the state number, the distance and the way the text's address is loaded, and nothing is found where a check fails; with
VOICE_REAL=<Connectivity> also on a car's own file. plugin/boot.sh's part with the real ksh: copy, link, the switch off, a changed
factory file, the three failed starts, Connectivity gone."""
import os, shutil, struct, subprocess, tempfile, time, unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
MAIN = r'''
#include <cstdio>
#include <vector>
#include "voice.h"
int main(int, char **v) {
  FILE *f = fopen(v[1], "rb"); std::vector<unsigned char> b(1 << 25); size_t n = fread(b.data(), 1, b.size(), f);
  b.resize(n); b.shrink_to_fit();
  const char *w; bool d; unsigned a = voice::find(b.data(), (unsigned)n, &w, &d);
  printf("%u %d %s", a, d, w);
}
'''
VA = 0x100000


def program(reg=3, state=5, pad=0, movw=False, second=True, same_end=True, exit_ok=True, twice=1, copies=1, nop=False, gap=0):
    """an ELF whose code holds handleAltAudioUpdate as compilers write it; returns (bytes, the branch's offset)"""
    b = lambda op, at, to: op | ((to - at - 8) >> 2 & 0xffffff)
    code = [0xe1a00000] * (0x40 + pad)
    where = []
    for _ in range(copies):
        o = 0x1000 + 4 * len(code)
        f = [0xe92d41f0, None, 0xe24dd018, 0xe3a01000 | (state if second else state + 1), 0xe5903000 | reg << 12, 0xe12fff30 | reg,
             None, None, 0xe3500000, 0xe3a02075] + [0xe1a04000] * (4 + gap)
        f += [0xe3a01000 | state, 0xe2830e4e, 0xe5933000, 0xe12fff30 | reg, 0xe3500000]
        br = len(f)
        end = br + 8 + (0 if same_end else 0)
        f += [0, 0xe5943024, 0xe302231a, 0xe594002c, 0xeb000100, 0, 0xe5943030, 0xe1a00000]
        f += [0xe28dd018 if exit_ok else 0xe1a00000, 0xe8bd81f0]
        f[br] = 0xe1a00000 if nop else b(0x0a000000, 4 * br, 4 * end)
        f[br + 5] = b(0xea000000, 4 * (br + 5), 4 * (end if same_end else br + 6))
        f[1] = f[6] = f[7] = 0xe1a00000
        where.append(o + 4 * br)
        f.append('lit')
        code += f
        code += [0xe92d4010, 0xe8bd8010]
    text = 0x1000 + 4 * len(code) + 64
    if movw:
        i = code.index('lit')
        base = i - (len(f) - 1)
        a = VA + text
        code[base + 6] = 0xe3001000 | (a & 0xf000) << 4 | a & 0xfff
        code[base + 7] = 0xe3401000 | (a >> 16 & 0xf000) << 4 | a >> 16 & 0xfff
    code = [(0xe1a00000 if movw else VA + text) if c == 'lit' else c for c in code]
    body = struct.pack('<%dI' % len(code), *code).ljust(text - 0x1000, b'\0')
    body += b'[Client: %d] handleAltAudioUpdate: bDuckAudio: %d, TurnByTurn %s\0' * twice
    body += b'handleAltAudioUpdate\0' + b'\0' * 64
    size = 0x1000 + len(body)
    head = b'\x7fELF\1\1\1' + b'\0' * 9 + struct.pack('<HHIIIIIHHHHHH', 2, 40, 1, VA + 0x1000, 52, 0, 0x5000002, 52, 32, 1, 40, 0, 0)
    head += struct.pack('<8I', 1, 0, VA, VA, size, size, 5, 0x1000)
    return head.ljust(0x1000, b'\0') + body, where[0]


class Find(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.d = tempfile.mkdtemp()
        Path(cls.d, 'm.cpp').write_text(MAIN)
        subprocess.run([shutil.which('g++') or 'clang++', '-O1', '-g', '-fsanitize=address,undefined', '-fno-sanitize-recover', '-I', str(ROOT / 'src'), '-o', cls.d + '/m', cls.d + '/m.cpp'], check=True)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.d)

    def find(self, data):
        Path(self.d, 'x').write_bytes(data)
        r = subprocess.run([self.d + '/m', self.d + '/x'], capture_output=True, text=True, check=True).stdout.split(' ', 2)
        return int(r[0]), int(r[1]), r[2]

    def test_found(self):
        for kw in ({}, dict(reg=7), dict(state=9), dict(pad=5000), dict(movw=True), dict(movw=True, reg=2, state=4, pad=77), dict(gap=9)):
            data, at = program(**kw)
            self.assertEqual(self.find(data), (at, 0, ''), kw)

    def test_refused(self):
        for kw in (dict(second=False), dict(same_end=False), dict(exit_ok=False), dict(twice=2), dict(twice=0), dict(copies=2)):
            at, done, why = self.find(program(**kw)[0])
            self.assertEqual(at, 0, kw)
            self.assertTrue(why)
        self.assertEqual(self.find(b'\x7fELF' + b'\xff' * 9000)[0], 0)
        data, _ = program()
        for n in (100, 0xfff, 0x1010, len(data) // 2, len(data) - 100):  # cut files
            self.assertEqual(self.find(data[:n])[0], 0)

    def test_already_changed(self):
        data, at = program(nop=True)
        self.assertEqual(self.find(data)[:2], (at, 1))

    def test_real(self):
        p = os.environ.get('VOICE_REAL')
        if not p:
            self.skipTest('VOICE_REAL not set')
        data = Path(p).read_bytes()
        at, done, why = self.find(data)
        self.assertTrue(at, why)
        self.assertEqual(data[at + 3], 0x0a)
        self.assertEqual(self.find(data[:at] + b'\0\0\xa0\xe1' + data[at + 4:])[:2], (at, 1))


@unittest.skipUnless(shutil.which('ksh'), 'ksh not found')
class Boot(unittest.TestCase):
    def setUp(self):
        self.t = Path(tempfile.mkdtemp())
        self.d, self.pl, self.bin = self.t / 'cfg', self.t / 'pl', self.t / 'bin'
        for x in (self.d, self.pl, self.bin):
            x.mkdir()
        (self.pl / 'hud_only').write_text('1')
        (self.pl / 'libcpprobe.so').write_text('')
        self.disk, self.sys = self.t / 'disk', self.t / 'sys'
        self.disk.write_text('factory-A')
        # the unit's tools: ln -sP, pidin (HmiMain3D / Connectivity up?), the maker (/bin/cat with the library)
        self.tool('ln', '[ "$1" = -sP ] || exit 1\nexec /bin/ln -sfn "$2" "$3"')
        self.tool('pidin', 'case "$*" in *Conn*) [ -f %s/conn_up ] && echo "42 x/Connectivity" ;; *) [ -f %s/hmi_up ] && echo HmiMain3D ;; esac; exit 0' % (self.t, self.t))
        self.tool('make', '[ -n "$CPA_VOICE_PID" ] && { echo "in memory: changed $CPA_VOICE_PID"; exit 0; }\necho run >> %s/makes; [ -f %s/bad ] && { echo "voice=no no place fits"; exit 0; }\nsed s/factory/changed/ "$CPA_VOICE_IN" > "$CPA_VOICE_OUT"; chmod 755 "$CPA_VOICE_OUT"; echo "voice=ok place 0x4fc44c, 9 bytes"' % (self.t, self.t))
        (self.d / 'kombi_voice').write_text('1')

    def tearDown(self):
        shutil.rmtree(self.t)

    def tool(self, n, body):
        (self.bin / n).write_text('#!/bin/sh\n' + body + '\n')
        (self.bin / n).chmod(0o755)

    def flag(self, n, on=True):
        (self.t / n).write_text('') if on else (self.t / n).unlink(missing_ok=True)

    def run_boot(self, hmi=False, up_after=True, wait=1.6):
        if not hmi and self.sys.is_symlink():
            self.sys.unlink()  # the unit forgets the links at a reboot
        self.flag('hmi_up', hmi)
        self.flag('conn_up', hmi)
        e = dict(os.environ, PATH='%s:%s' % (self.bin, os.environ['PATH']), CPM_DIR=str(self.d), CPM_PLUGIN_DIR=str(self.pl), CPM_LOG=str(self.t / 'log'),
                 CPM_CONN=str(self.sys), CPM_CONN_DISK=str(self.disk), CPM_VOICE='1', CPM_VOICE_S='1', CPM_VOICE_CAT=str(self.bin / 'make'))
        e['PRELOAD_IGNORED'] = '1'
        subprocess.run(['ksh', str(ROOT / 'plugin/boot.sh')], env=e, check=True, stderr=subprocess.DEVNULL)
        if not hmi:
            self.flag('conn_up', up_after)
        time.sleep(wait)
        return (self.t / 'log').read_text()

    def linked(self):
        return self.sys.is_symlink() and self.sys.read_text() == 'changed-A'

    def test_install_then_boot(self):
        self.run_boot(hmi=True, wait=0)  # the installer's run makes the copy, no link
        self.assertTrue((self.d / 'voice/Connectivity').exists())
        self.assertFalse(self.sys.exists())
        log = self.run_boot()
        self.assertTrue(self.linked())
        self.assertIn('runs with it, 40 s after the start (pid 42, in memory: changed 42)', log)
        self.assertFalse((self.d / 'voice/try').exists())
        self.run_boot()
        self.assertEqual((self.t / 'makes').read_text(), 'run\n')  # made once
        self.assertEqual(self.disk.read_text(), 'factory-A')

    def test_off(self):
        self.run_boot(hmi=True, wait=0)
        (self.d / 'kombi_voice').unlink()
        self.run_boot(wait=0)
        self.assertFalse(self.sys.exists())

    def test_missing_copy_made_in_the_background(self):
        self.run_boot()
        self.assertFalse(self.sys.exists())
        self.assertTrue((self.d / 'voice/size').exists())
        self.run_boot()
        self.assertTrue(self.linked())

    def test_not_a_fitting_car(self):
        self.flag('bad')
        log = self.run_boot(hmi=True, wait=0)
        self.assertIn('the car stays as it was: voice=no no place fits', log)
        self.run_boot()
        self.assertFalse(self.sys.exists())

    def test_factory_file_changed(self):
        self.run_boot(hmi=True, wait=0)
        self.disk.write_text('factory-newer')
        self.run_boot()
        self.assertFalse(self.sys.exists())  # not the old copy with the new libraries

    def test_connectivity_dies(self):
        self.run_boot(hmi=True, wait=0)
        log = self.run_boot(up_after=False)
        self.assertIn('switched OFF', log)
        self.assertFalse((self.d / 'kombi_voice').exists())
        self.run_boot(wait=0)
        self.assertFalse(self.sys.exists())

    def test_three_cut_starts(self):
        self.run_boot(hmi=True, wait=0)
        for i in range(3):  # each start ends before its 40 s
            (self.d / 'voice/try').write_text(str(i))
            (self.d / 'kombi_voice').write_text('1')
            self.run_boot(wait=1.6)
            self.assertTrue(self.linked())
        (self.d / 'voice/try').write_text('3')
        self.run_boot(wait=0)
        self.assertFalse(self.sys.exists())
        self.assertTrue((self.d / 'kombi_voice').exists())   # 상허니 (2027-01-02): left out once, the driver's switch stays, then tried again
        self.assertEqual((self.d / 'voice/try').read_text().strip(), '2')
        self.run_boot(wait=1.6)
        self.assertTrue(self.linked())

    def test_safe_mode(self):
        self.run_boot(hmi=True, wait=0)
        (self.d / 'safe_mode').write_text('1')
        self.run_boot(wait=0)
        self.assertFalse(self.sys.exists())


if __name__ == '__main__':
    unittest.main()
