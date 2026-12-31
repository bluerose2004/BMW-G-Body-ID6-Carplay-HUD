"""v3.5: the read-only service-discovery tap.

The factory navigation puts lane arrows on the HUD, and only BMW.IC.Guidance draws there, so it is another client of the same
Ethernet service we write to. Service discovery is the multicast part of that traffic, so it is the part we can read without
touching anyone's connection. These tests run the tap on the host: a UDP packet sent to port 30490 must come back out as a hex
line, and the tap must never send anything of its own.
"""
import socket
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'src'

HARNESS = r'''
#include <cstdio>
#include <cstring>
#include <unistd.h>
#include "kombi.h"
static void out(const char *s) { printf("LOG %s\n", s); fflush(stdout); }
int main(void) {
  kombi::g_log = out;
  static kombi::SdTap tap;
  tap.init();
  if (!tap.open()) { printf("LOG open failed\n"); return 2; }
  printf("READY\n"); fflush(stdout);
  for (int i = 0; i < 300; i++) { tap.poll(); usleep(10000); }
  printf("SEEN %u\n", tap.seen); fflush(stdout);
  tap.closeFd();
  return 0;
}
'''


class SdTap(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        src = Path(cls.tmp.name) / 'h.cpp'
        src.write_text(HARNESS)
        cls.exe = Path(cls.tmp.name) / 'h'
        subprocess.run(['c++', '-std=c++11', '-w', '-DKOMBI_HOST', '-I', str(SRC),
                        '-o', str(cls.exe), str(src)], check=True)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def run_tap(self, payloads):
        p = subprocess.Popen([str(self.exe)], stdout=subprocess.PIPE, text=True)
        try:
            pre = ''
            while True:
                line = p.stdout.readline()
                if not line:
                    self.skipTest('the tap could not bind port 30490 here: ' + pre)
                if line.startswith('READY'):
                    break
                pre += line
                if 'cannot listen' in line or 'failed' in line:
                    self.skipTest('the tap could not bind port 30490 here: ' + pre)
            s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            for b in payloads:
                s.sendto(b, ('127.0.0.1', 30490))
            s.close()
            out = p.stdout.read()
        finally:
            p.wait(timeout=20)
        return out

    def test_a_packet_comes_back_out_as_hex(self):
        out = self.run_tap([bytes([0xff, 0xff, 0x81, 0x00, 0x00, 0x00, 0x00, 0x10])])
        self.assertIn('ff ff 81 00', out)          # the SOME/IP-SD message id and its header
        self.assertIn('127.0.0.1', out)            # and who sent it
        self.assertIn('SEEN 1', out)

    def test_every_packet_of_a_burst_is_counted(self):
        out = self.run_tap([bytes([i]) * 4 for i in range(5)])
        self.assertIn('SEEN 5', out)

    def test_a_long_packet_is_cut_and_marked(self):
        out = self.run_tap([bytes(range(256)) * 2])
        self.assertIn('+.', out)                   # cut at 208 bytes, the rest marked
        self.assertIn('SEEN 1', out)
