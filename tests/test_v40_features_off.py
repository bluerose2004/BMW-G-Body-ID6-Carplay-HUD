"""2026-12-30, 상허니: "Only switch the features off": usb.sh off makes one file; from the next start on boot.sh starts no picture and makes no link, the USB
rows are still taken, and an install takes the file away and links again. The whole removal works from there too."""
import importlib.util, os, shutil, signal, subprocess, tempfile, time, unittest
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('tr', ROOT / 'tests/test_v51_remove.py'); tr = importlib.util.module_from_spec(spec); spec.loader.exec_module(tr)
KSH = shutil.which('ksh')

@unittest.skipUnless(KSH, 'no ksh')
class Off(tr.Remove):
    # the inherited tests run as they are; here the action can be chosen
    def act(self, a, **env):
        b = Path.read_text
        r = self.root; u = b(ROOT / 'plugin/usb.sh')
        for p in ('/dev/shmem', '/mnt/umass', '/var/iap', '/fs/sda1', '/var/opt/hmi', '/var/opt/carplay-advanced-upload'): u = u.replace(p, str(r) + p)
        u = u.replace('PATH=/bin:/usr/bin:/sbin:/usr/sbin:/proc/boot:$PATH', 'PATH=$PATH').replace('sh $RM uninstall', KSH + ' $RM uninstall')
        (r / 'usb.sh').write_text(u); (r / 'dev/shmem').mkdir(parents=True, exist_ok=True)
        e = dict(self.env, USB_SS=str(self.p['START_SCREEN']), USB_MMI=str(self.p['MMIPOD']), USB_CONN=str(self.p['CONNECTIVITY']), USB_BK=str(self.p['BACKUPS']),
                 USB_ONOFF_BINS=str(self.bin / 'OnOffDSICommander'), USB_REBOOT_WAIT='0', **env)
        subprocess.run([KSH, str(r / 'usb.sh'), a, 'pip'], env=e, capture_output=True, text=True, timeout=60)
        return (r / 'dev/shmem/carplaymenu-usb.log').read_text()
    def test_off_and_back(self):
        (self.p['PLUGIN'] / 'boot.sh').write_text((ROOT / 'plugin/boot.sh').read_text())
        (self.p['SETTINGS'] / 'kombi_ar').write_text('1')
        ss = self.p['START_SCREEN'].read_bytes(); files = sorted(q.name for q in self.p['PLUGIN'].iterdir())
        log = self.act('off')
        self.assertIn('ok features off', log); self.assertIn('appreset', self.calls_file.read_text())
        off = self.p['SETTINGS'] / 'features_off'
        self.assertTrue(off.exists()); self.assertEqual((self.p['SETTINGS'] / 'kombi_ar').read_text(), '1')
        self.assertEqual(self.p['START_SCREEN'].read_bytes(), ss); self.assertEqual(sorted(q.name for q in self.p['PLUGIN'].iterdir()), files)
        # the links are gone with the restart; then the same package again: everything on
        for k in ('MMIPOD', 'CONNECTIVITY'):
            self.p[k].unlink(); Path(str(self.p[k]) + '.factory').rename(self.p[k])
        (self.p['SETTINGS'] / 'hud_guidance').write_text('1')
        out = self.run_script('install', '--payload', str(self.root / 'plugin'), '--kind', 'id6', '--mode', 'hud', '--yes')
        self.assertFalse(off.exists()); self.assertTrue(self.p['MMIPOD'].is_symlink()); self.assertEqual((self.p['SETTINGS'] / 'kombi_ar').read_text(), '1')
    def test_a_failed_install_stays_off(self):
        off = self.p['SETTINGS'] / 'features_off'; off.write_text('1')
        (self.root / 'plugin/boot.sh').write_text('if [ x ]; then\n')
        self.run_script('install', '--payload', str(self.root / 'plugin'), '--kind', 'id6', '--mode', 'hud', '--yes', rc=1)
        self.assertTrue(off.exists())
    def test_an_old_boot_sh(self):
        self.assertIn('nothing switched off', self.act('off')); self.assertFalse((self.p['SETTINGS'] / 'features_off').exists())
    def test_all_removed_from_off(self):
        (self.p['SETTINGS'] / 'features_off').write_text('1')
        for k in ('MMIPOD', 'CONNECTIVITY'):
            self.p[k].unlink(); Path(str(self.p[k]) + '.factory').rename(self.p[k])
        self.assertIn('ok removed', self.act('remove'))
        for k, b in self.factory.items(): self.assertEqual(self.p[k].read_bytes(), b, k)
        for k in ('PLUGIN', 'SETTINGS'): self.assertFalse(self.p[k].exists(), k)

@unittest.skipUnless(KSH, 'no ksh')
class Boot(unittest.TestCase):
    def test_boot(self):
        with tempfile.TemporaryDirectory() as t:
            t = Path(t); d, pl, b = t / 'carplaymenu', t / 'pl', t / 'bin'
            for x in (d / 'bin', d / 'voice', pl, b): x.mkdir(parents=True)
            for f in ('hud_guidance', 'mm-ipod', 'bin/mm-ipod', 'kombi_pip', 'kombi_voice'): (d / f).write_text('1')
            for f in ('hud_only', 'libcpprobe.so', 'CarPlayMenu.manifest'): (pl / f).write_text('1')
            (pl / 'usb.sh').write_text('echo "$1 $2" >> %s\n' % (t / 'asked'))
            (b / 'ln').write_text('#!/bin/sh\necho "$@" >> %s\n' % (t / 'ln')); (b / 'ln').chmod(0o755)
            s = (ROOT / 'plugin/boot.sh').read_text().replace('/dev/shmem/', str(t) + '/').replace('/bin/ksh', KSH).replace('/opt/conn/', str(t) + '/opt/conn/')
            (t / 'boot.sh').write_text(s)
            e = dict(os.environ, PATH=str(b) + ':' + os.environ['PATH'], CPM_DIR=str(d), CPM_PLUGIN_DIR=str(pl), CPM_LOG=str(t / 'log'), CPM_PIP='1', CPM_PPID=str(t / 'pid'))
            def go():
                p = subprocess.Popen([KSH, str(t / 'boot.sh')], env=e, stderr=subprocess.DEVNULL, start_new_session=True); p.wait(20); return p.pid
            pid = go()                                                    # on: the picture and the link
            try: self.assertTrue((t / 'pid').exists()); self.assertIn('mm-ipod', (t / 'ln').read_text())
            finally: os.killpg(pid, signal.SIGKILL)
            (t / 'pid').unlink(); (t / 'ln').unlink(); (d / 'pip_try').unlink(missing_ok=True)
            (d / 'features_off').write_text('1')
            pid = go()
            try:
                self.assertFalse((t / 'pid').exists()); self.assertFalse((t / 'ln').exists()); self.assertFalse((d / 'pip_try').exists())
                self.assertIn('features_off: no picture, no links', (t / 'log').read_text())
                self.assertTrue((pl / 'CarPlayMenu.manifest').exists())   # the menu stays
                for a in ('update', 'copy', 'reboot', 'remove'):          # and its rows are taken without CarPlay
                    (t / 'carplaymenu-usbreq').write_text('USB1 1 %s\n' % a)
                    for _ in range(80):
                        if (t / 'asked').exists() and a in (t / 'asked').read_text(): break
                        time.sleep(0.1)
                    self.assertIn(a + ' pip', (t / 'asked').read_text())
            finally: os.killpg(pid, signal.SIGKILL)
class Menu(unittest.TestCase):
    def test_everywhere(self):
        c = (ROOT / 'src/cpm.cpp').read_text(); x = (ROOT / 'plugin/CarPlayMenu-hud.xml').read_text()
        self.assertIn('kActOff = 2050, kModelOff = 2051', c); self.assertIn('self->addHandler(usb::kActOff, d);', c)
        self.assertLess(x.index('action="2050"'), x.index('action="2040"')); self.assertIn('id="2055"', x)
        self.assertIn('"remove", "off", "back" };', (ROOT / 'src/pipon.h').read_text()); self.assertIn('"USB1 off"', (ROOT / 'plugin/boot.sh').read_text())
        self.assertLess(c.index('if (g_off) { logLine("CarPlayMenu: the features'), c.index('hud::learnSetup();  // 1.4.9'))
        self.assertEqual((ROOT / 'plugin/remover.sh').read_text(), (ROOT / 'carplay-advanced.sh').read_text())
del tr
if __name__ == '__main__': unittest.main()
