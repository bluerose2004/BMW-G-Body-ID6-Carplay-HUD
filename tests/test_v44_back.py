"""v4.4, 상허니 (2026-12-31 23:36 "4.4버전으로 이전버전으로 돌리기 기능은 만들자"): usb.sh back puts the version before back, from the installer's own backup and by the
installer: the settings stay, anything failing leaves the version in use, and nothing the unit came with is touched."""
import importlib.util, shutil, subprocess, unittest
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('ti', ROOT / 'tests/test_installer.py'); ti = importlib.util.module_from_spec(spec); spec.loader.exec_module(ti)
KSH = shutil.which('ksh')


@unittest.skipUnless(KSH, 'no ksh')
class Back(ti.Base, unittest.TestCase):
    SHELL = KSH
    def setUp(self):
        super().setUp(); (self.root / 'mnt/umass0').mkdir(parents=True); (self.root / 'fs/sda1/opt').mkdir(parents=True, exist_ok=True)
    def put(self, tag, build=None, **kw):            # a package installed on the unit
        pay = self.payload(tag.encode()); (pay / 'usb.sh').write_text('#!/bin/ksh\n# %s\nexit 0\n' % tag); (pay / 'remover.sh').write_text(self.script.read_text())
        (pay / 'roadkind.bin').write_bytes(b'RKD2' + tag.encode() * 500)
        for n in ('VERSION', 'BUILD'): (self.root / n).unlink(missing_ok=True)
        if build: (self.root / 'VERSION').write_text('4.4\n'); (self.root / 'BUILD').write_text(build + '\n')
        return self.run_script('install', '--payload', str(pay), '--kind', 'id6', '--mode', 'hud', '--yes', **kw)
    def back(self, **env):
        r = self.root; u = (ROOT / 'plugin/usb.sh').read_text()
        for p in ('/dev/shmem', '/mnt/umass', '/var/iap', '/fs/sda1', '/var/opt/hmi'): u = u.replace(p, str(r) + p)
        u = u.replace('PATH=/bin:/usr/bin:/sbin:/usr/sbin:/proc/boot:$PATH', 'PATH=$PATH').replace('sh carplay-advanced.sh install', KSH + ' carplay-advanced.sh install')
        (r / 'u.sh').write_text(u); (r / 'dev/shmem').mkdir(parents=True, exist_ok=True)
        e = dict(self.env, USB_BK=str(self.p['BACKUPS']), USB_ONOFF_BINS=str(self.bin / 'OnOffDSICommander'), USB_REBOOT_WAIT='0', **env)
        subprocess.run([KSH, str(r / 'u.sh'), 'back', 'mm-ipod'], env=e, capture_output=True, text=True, timeout=120)
        return (r / 'dev/shmem/carplaymenu-usb.log').read_text().strip()
    def files(self): return {q.name: q.read_bytes() for q in self.p['PLUGIN'].iterdir()}
    def lib(self): return (self.p['PLUGIN'] / 'libcpprobe.so').read_bytes()

    def test_back_and_forward_again(self):
        self.put('old', '26010101'); old = self.files(); s = self.p['SETTINGS']; (s / 'kombi_pip_map').write_text('1')
        self.put('new', '26020202'); new = self.files(); (s / 'kombi_ar').write_text('1')
        ss = self.p['START_SCREEN'].read_bytes()
        log = self.back()
        self.assertIn('ok CPA_own v4.4 (26010101) is back', log)
        self.assertEqual(self.files(), old)                                              # every file as it was, the map too
        self.assertEqual(((s / 'kombi_pip_map').read_text(), (s / 'kombi_ar').read_text()), ('1', '1'))      # the settings of now
        self.assertEqual(self.p['START_SCREEN'].read_bytes(), ss); self.assertEqual(self.hooked(), 1); self.assertTrue(self.p['MMIPOD'].is_symlink())
        self.assertIn('appreset', self.calls_file.read_text())
        self.assertFalse((self.root / 'fs/sda1/opt/cpa-own/back').exists())             # nothing left over
        self.assertEqual(len(self.backups('install')), 1); self.assertEqual(len(list((self.root / 'mnt/umass0').glob('cpa_*_back.log'))), 1)
        self.assertIn('ok CPA_own v4.4 (26020202) is back', self.back()); self.assertEqual(self.files(), new)
    def test_the_same_version_twice(self):
        self.put('old'); old = self.files(); self.put('new'); self.assertIn('the backup with the version before stays', self.put('new')); self.put('new')
        self.assertEqual(len(self.backups('install')), 2)                                # no more than one more
        self.assertIn('ok an earlier version is back', self.back()); self.assertEqual(self.files(), old); self.assertEqual(len(self.backups('install')), 1)
    def test_nothing_before(self):
        self.put('one'); f = self.files(); self.assertIn('fail no version before this one', self.back()); self.assertEqual(self.files(), f)
        self.put('one'); f = self.files(); self.assertIn('fail no version before this one', self.back()); self.assertEqual(self.files(), f)
    def test_a_damaged_backup(self):
        self.put('old'); self.put('new'); f = self.files(); s = sorted(q.name for q in self.p['SETTINGS'].iterdir() if q.name != 'logs')
        (b,) = self.backups('install'); (b / 'plugin/librghook.so').write_bytes(b'short')
        self.assertIn('fail not gone back', self.back()); self.assertEqual(self.files(), f); self.assertEqual(self.hooked(), 1)
        self.assertEqual(sorted(q.name for q in self.p['SETTINGS'].iterdir() if q.name != 'logs'), s); self.assertFalse((self.root / 'fs/sda1/opt/cpa-own/back').exists())
        self.assertNotIn('appreset', self.calls_file.read_text() if self.calls_file.exists() else '')
    def test_cut_off_in_the_middle(self):                                                # the installer's own way back
        self.put('old'); self.put('new'); f = self.files()
        self.assertIn('fail not gone back', self.back(TEST_SYNC_RC='1')); self.assertEqual(self.files(), f); self.assertTrue(self.p['MMIPOD'].is_symlink())
    def test_no_room(self):
        self.put('old'); self.put('new'); f = self.files(); n = len(self.backups())
        (self.bin / 'df').write_text('#!/bin/sh\necho x; echo "/dev/hd0 100000 99000 1000 99% /"\n'); (self.bin / 'df').chmod(0o755)
        self.assertIn('fail not enough room', self.back()); self.assertEqual(self.files(), f); self.assertEqual(len(self.backups()), n)
    def test_half_a_folder_is_not_taken(self):
        self.put('old'); self.put('new'); (b,) = self.backups('install'); (b / 'plugin/usb.sh').unlink()
        self.assertIn('fail no version before this one', self.back())
    def test_from_a_version_without_remover(self):                                       # PirouetteFlip's
        self.put('old'); self.put('new'); (b,) = self.backups('install'); (b / 'plugin/remover.sh').unlink()
        self.assertIn('is back', self.back()); self.assertTrue((self.p['PLUGIN'] / 'remover.sh').exists())
    def test_from_features_off(self):
        self.put('old'); self.put('new'); off = self.p['SETTINGS'] / 'features_off'; off.write_text('1'); self.assertIn('is back', self.back()); self.assertFalse(off.exists())
    # ---- 상허니 (2027-01-01 00:06 "nexthud에서 넘어온 차도 이전버전으로 돌리면 NEXTHuD로 돌아가게 해줘")
    def from_nexthud(self, tag='new'):
        """the unit as NEXTHUD's update from USB leaves it (its folder in a backup of its own, a part of ours in use), then our install"""
        P, S, B = self.p['PLUGIN'], self.p['SETTINGS'], self.p['BACKUPS']
        self.put('any'); shutil.rmtree(P); shutil.rmtree(S)
        for b in self.backups(): shutil.rmtree(b)
        a = B / '20200101-000000-7-usb/plugin'; a.mkdir(parents=True); (a.parent / 'COMMITTED').write_text('x')
        for n in ('CarPlayMenu.manifest', 'CarPlayMenu.xml', 'CarPlayMenu_ALL_Texts.zip', 'libCarPlayMenu.so', 'librghook.so', 'libcpprobe.so', 'libcpreboot.so'): (a / n).write_text('NEXTHUD ' + n)
        for n in ('boot.sh', 'restart.sh', 'update.sh'): (a / n).write_text('#!/bin/ksh\n# NEXTHUD\nexit 0\n')
        (a / 'version').write_text('G30-NEXTHUD-v2.0.3-beta\n')
        (S / 'bin').mkdir(parents=True); (S / 'bin/mm-ipod').write_text('mm-ipod'); (S / 'mm-ipod').write_text('#!/bin/ksh\n'); (S / 'nexthud_theme').write_text('11'); (S / 'hud_guidance').write_text('1')
        P.mkdir(); (P / 'version').write_text('G30-CPA_own-v4.4\n'); (P / 'update.sh').write_text('part'); (P / 'boot.sh').write_text('part'); (P / 'CarPlayMenu.manifest').write_text('part')
        self.nh = {q.name: q.read_bytes() for q in a.iterdir()}; self.nhs = self.tree(S)
        return self.put(tag)
    def tree(self, d): return {str(q.relative_to(d)): q.read_bytes() for q in d.rglob('*') if q.is_file() and q.parent.name != 'logs'}
    def test_back_to_nexthud(self):
        self.assertIn('G30-NEXTHUD-v2.0.3-beta is kept as the version before', self.from_nexthud()); new = self.files()
        self.assertEqual(len(self.backups()), 1); (self.p['SETTINGS'] / 'kombi_ar').write_text('1')
        self.assertIn('ok G30-NEXTHUD-v2.0.3-beta is back', self.back())
        self.assertEqual(self.files(), self.nh); self.assertEqual(self.tree(self.p['SETTINGS']), self.nhs)       # all of it as it was
        self.assertEqual(self.hooked(), 1); self.assertIn('appreset', self.calls_file.read_text())
        (b,) = self.backups(); self.assertEqual({q.name: q.read_bytes() for q in (b / 'plugin').iterdir()}, new)   # ours is what NEXTHUD's own "go back" finds
        self.assertTrue((b / 'COMMITTED').exists()); self.assertEqual((b / 'settings/kombi_ar').read_text(), '1')
    def test_nexthud_stays_when_installed_twice(self):
        self.from_nexthud(); self.put('new'); self.put('new'); self.assertIn('ok G30-NEXTHUD-v2.0.3-beta is back', self.back()); self.assertEqual(self.files(), self.nh); self.assertEqual(self.tree(self.p['SETTINGS']), self.nhs)
    def test_a_newer_one_goes_back_to_ours(self):
        self.from_nexthud(); one = self.files(); self.put('newer'); self.assertIn('an earlier version is back', self.back()); self.assertEqual(self.files(), one)
    def test_nexthud_damaged(self):
        for n in ('libcpprobe.so', 'boot.sh'):
            self.from_nexthud(); f, s = self.files(), self.tree(self.p['SETTINGS']); (b,) = self.backups(); (b / 'plugin' / n).write_text('' if n[0] == 'l' else 'if [ x ]; then\n')
            self.assertIn('nothing changed', self.back()); self.assertEqual((self.files(), self.tree(self.p['SETTINGS'])), (f, s))
    def test_every_rename_failing(self):                                                 # at each of them: ours whole again
        real = shutil.which('mv')
        for k in range(1, 5):
            self.from_nexthud(); f, s = self.files(), self.tree(self.p['SETTINGS']); c = self.root / 'n'; c.write_text('0')
            (self.bin / 'mv').write_text('#!/bin/sh\nn=$(($(cat %s) + 1)); echo $n > %s; [ $n -eq %d ] && exit 1\nexec %s "$@"\n' % (c, c, k, real)); (self.bin / 'mv').chmod(0o755)
            log = self.back(); (self.bin / 'mv').unlink()
            self.assertIn('fail not gone back', log, k); self.assertEqual((self.files(), self.tree(self.p['SETTINGS'])), (f, s), k)
            self.assertIn('ok G30-NEXTHUD-v2.0.3-beta is back', self.back(), k); self.assertEqual((self.files(), self.tree(self.p['SETTINGS'])), (self.nh, self.nhs), k)   # and the next press works
            shutil.rmtree(self.root / 'dev/shmem')


class Menu(unittest.TestCase):
    def test_everywhere(self):
        r = lambda f: (ROOT / f).read_text()
        c = r('src/cpm.cpp'); self.assertIn('kActBack = 2210, kModelBack = 2211', c); self.assertIn('self->addHandler(usb::kActBack, d);', c)
        for f in ('CarPlayMenu.xml', 'CarPlayMenu-hud.xml', 'CarPlayMenu-tests.xml', 'CarPlayMenu-hud-tests.xml'):
            x = r('plugin/' + f); self.assertLess(x.index('action="2200"'), x.index('action="2030"'))
            for i in ('raAction id="2210"', 'hmiAction id="2200" target="2204"', 'hmiState id="2204"', 'hmiState id="2206"', 'hmiState id="2215"', 'raBoolModel id="2211"'): self.assertEqual(x.count(i), 1, (f, i))
        self.assertIn('"off", "back" };', r('src/pipon.h')); self.assertIn('"USB1 back"', r('plugin/boot.sh')); self.assertIn("act[3] = 'k'", r('src/rghook.c'))
        self.assertEqual(r('carplay-advanced.sh'), r('plugin/remover.sh'))
        t = {}; exec(compile(r('src/texts.py').split('LANGS')[0], str(ROOT / 'src/texts.py'), 'exec'), {'__file__': str(ROOT / 'src/texts.py')}, t)
        for k in range(354, 359): self.assertIn(k, t['KO']); self.assertIn(k, t['TEXTS'])


if __name__ == '__main__':
    unittest.main()
