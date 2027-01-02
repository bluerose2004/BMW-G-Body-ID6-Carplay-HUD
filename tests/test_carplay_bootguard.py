"""The bootloop guard in the CarPlayMenu plugin's boot.sh: failed boots in a row (boot_pending left over) -> safe mode at 3, the plugin
disabled at 3 more while in safe mode; a good boot (the plugin deleted boot_pending) resets the count. Runs the real boot.sh with ksh
on folders in a temp dir (CPM_DIR / CPM_PLUGIN_DIR / CPM_LOG); no switch files, so it makes no links."""
import os
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

BOOT = Path(__file__).resolve().parents[1] / 'plugin/boot.sh'
KSH = shutil.which('ksh')


@unittest.skipUnless(KSH, 'no ksh')
class BootGuard(unittest.TestCase):
    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp())
        self.d = self.tmp / 'carplaymenu'
        self.pl = self.tmp / 'Plugins/CarPlayMenu'
        self.d.mkdir()
        self.pl.mkdir(parents=True)
        (self.pl / 'CarPlayMenu.manifest').write_text('m')
        self.log = self.tmp / 'log'

    def tearDown(self):
        shutil.rmtree(self.tmp)

    def boot(self, good=False, hmi_running=False):
        """One boot: boot.sh, then (good) the plugin deleting boot_pending after its minute. hmi_running: a fake pidin that lists
        HmiMain3D (boot.sh run by the installer on a running unit)."""
        env = dict(os.environ, CPM_DIR=str(self.d), CPM_PLUGIN_DIR=str(self.pl), CPM_LOG=str(self.log))
        if hmi_running:
            bin_ = self.tmp / 'bin'
            bin_.mkdir(exist_ok=True)
            (bin_ / 'pidin').write_text('#!/bin/sh\necho "  12345   1 /opt/hmi/bin/HmiMain3D  10r RUNNING"\n')
            (bin_ / 'pidin').chmod(0o755)
            env['PATH'] = f'{bin_}:{env["PATH"]}'
        subprocess.run([KSH, str(BOOT)], env=env, check=True)
        if good:
            (self.d / 'boot_pending').unlink(missing_ok=True)

    def strikes(self):
        return int((self.d / 'boot_strikes').read_text())

    def safe(self):
        return (self.d / 'safe_mode').exists()

    def enabled(self):
        return (self.pl / 'CarPlayMenu.manifest').exists()

    def test_good_boots_never_trip(self):
        for _ in range(5):
            self.boot(good=True)
        self.assertEqual(self.strikes(), 0)
        self.assertFalse(self.safe())
        self.assertTrue(self.enabled())

    def test_one_failed_boot_changes_nothing(self):
        self.boot()                 # failed (boot_pending left)
        self.boot(good=True)
        self.assertEqual(self.strikes(), 1)
        self.boot(good=True)
        self.assertEqual(self.strikes(), 0)
        self.assertFalse(self.safe())
        self.assertTrue(self.enabled())

    def test_three_failed_boots_safe_mode(self):
        for _ in range(3):
            self.boot()
        self.assertFalse(self.safe())
        self.boot(good=True)        # sees the 3rd failure
        self.assertTrue(self.safe())
        self.assertTrue(self.enabled())
        self.assertIn('SAFE MODE', self.log.read_text())
        self.boot(good=True)        # safe mode is sticky across good boots
        self.assertTrue(self.safe())

    def test_failing_in_safe_mode_disables_plugin(self):
        (self.d / 'safe_mode').write_text('1')
        for _ in range(3):
            self.boot()
        self.assertTrue(self.enabled())
        self.boot()
        self.assertFalse(self.enabled())
        self.assertTrue((self.pl / 'CarPlayMenu.manifest.disabled').exists())
        self.assertFalse((self.d / 'boot_pending').exists())   # disabled plugin: nobody would delete it

    def test_restart_to_apply_is_not_a_failure(self):
        # the plugin's onRestart deletes boot_pending and safe_mode before rebooting
        (self.d / 'safe_mode').write_text('1')
        self.boot()
        (self.d / 'boot_pending').unlink()
        (self.d / 'safe_mode').unlink()
        self.boot(good=True)
        self.assertEqual(self.strikes(), 0)
        self.assertFalse(self.safe())

    def test_run_while_hmi_is_up_is_not_a_boot(self):
        self.boot(good=True)        # a good boot: count 0, boot_pending gone after the plugin's minute
        self.boot(hmi_running=True)  # the installer's relink
        self.assertFalse((self.d / 'boot_pending').exists())
        self.assertEqual(self.strikes(), 0)
        self.assertIn('not a boot', self.log.read_text())
        self.boot(good=True)
        self.assertEqual(self.strikes(), 0)

    def test_hud_only_never_guards(self):
        # the HUD-only menu (turn-by-turn-only install) may never be started (a car not coded for apps): no strikes, no safe mode
        (self.pl / 'hud_only').write_text('1')
        for _ in range(8):
            self.boot()
        self.assertFalse((self.d / 'boot_pending').exists())
        self.assertFalse(self.safe())
        self.assertTrue(self.enabled())

    def test_v1502_kept_logs_turn_at_boot(self):
        # v1.5.02: the logs kept on the disk ($D/logs): at a boot x.log -> x.log.1 -> ... -> x.log.4 (four kept), boot.sh's lines also
        # go to the new carplaymenu.log; a run while the HMI is up turns nothing
        k = self.d / 'logs'
        self.boot(good=True)
        self.assertIn('boot.sh: start', (k / 'carplaymenu.log').read_text())
        (k / 'carplaymenu-update.log').write_text('update 1\n')
        for i in range(1, 7):
            (k / 'carplaymenu-usb.log').write_text('usb %d\n' % i)
            self.boot(good=True)
            self.assertEqual((k / 'carplaymenu-usb.log.1').read_text(), 'usb %d\n' % i)
            self.assertFalse((k / 'carplaymenu-usb.log').exists())
        self.assertEqual([(k / ('carplaymenu-usb.log.%d' % n)).read_text() for n in (1, 2, 3, 4)],
                         ['usb 6\n', 'usb 5\n', 'usb 4\n', 'usb 3\n'])                 # usb 1, 2 gone: four kept
        self.assertEqual((k / 'carplaymenu-update.log.4').read_text(), 'update 1\n')
        self.assertEqual(sorted(p.name for p in k.iterdir() if p.name.startswith('carplaymenu.log')),
                         ['carplaymenu.log', 'carplaymenu.log.1', 'carplaymenu.log.2', 'carplaymenu.log.3', 'carplaymenu.log.4'])
        (k / 'carplaymenu-usb.log').write_text('usb 4\n')
        self.boot(hmi_running=True)  # the installer's relink: nothing turned
        self.assertEqual((k / 'carplaymenu-usb.log').read_text(), 'usb 4\n')
        self.assertEqual((k / 'carplaymenu-usb.log.1').read_text(), 'usb 6\n')
        self.assertIn('not a boot', (k / 'carplaymenu.log').read_text())

    def test_v32_pip_log_kept(self):
        # car 2026-12-27: the PiP's log of the drive was gone after the restart
        k = self.d / 'logs'
        self.boot(good=True)
        for i in range(1, 7):
            (k / 'cpa-pip.log').write_text('pip %d\n' % i)
            self.boot(good=True)
        self.assertEqual([(k / ('cpa-pip.log.%d' % n)).read_text() for n in (1, 2, 3, 4)], ['pip 6\n', 'pip 5\n', 'pip 4\n', 'pip 3\n'])
        self.assertFalse((k / 'cpa-pip.log').exists() or (k / 'cpa-pip.log.5').exists())
        (k / 'cpa-pip.log').write_text('now\n')
        self.boot(hmi_running=True)
        self.assertEqual((k / 'cpa-pip.log').read_text(), 'now\n')

    def test_v24_pip_guard(self):
        # car 2026-12-25 12:51: a restart from the menu within 60 s switched the PiP off for good
        (self.pl / 'hud_only').write_text('1')
        (self.d / 'kombi_pip').write_text('1')
        (self.pl / 'libcpprobe.so').write_text('')
        e = dict(os.environ, CPM_DIR=str(self.d), CPM_PLUGIN_DIR=str(self.pl), CPM_LOG=str(self.log), CPM_PIP='1', CPM_PPID=str(self.tmp / 'pid'))
        def boot():
            (self.tmp / 'pid').unlink(missing_ok=True)
            subprocess.run(['ksh', str(BOOT)], env=e, check=True, stderr=subprocess.DEVNULL)
            k = self.tmp / 'pid'
            if k.exists():
                subprocess.run(['pkill', '-P', k.read_text().strip()]); subprocess.run(['kill', k.read_text().strip()])
                return True
            return False
        self.assertTrue(boot())
        self.assertTrue(boot())   # one and two starts cut short: still on
        self.assertTrue(boot())
        self.assertEqual((self.d / 'pip_try').read_text().strip(), '3')
        # 상허니 (2027-01-02): three short ones no longer switch it off: it begins a minute late, and a short start never gets that far
        def tries(): p = self.d / 'pip_try'; return p.read_text().strip() if p.exists() else None
        off = lambda: (self.d / 'pip_off').exists()
        for i in range(4): self.assertTrue(boot()); self.assertEqual(tries(), '3'); self.assertFalse(off())
        self.assertIn('begins in 60 s', self.log.read_text())
        (self.d / 'pip_try').write_text('4')                       # it began, a minute late, and died: off for that start and two more, then once more
        for i in range(3): self.assertFalse(boot()); self.assertTrue(off()); self.assertIsNone(tries())
        self.assertTrue(boot()); self.assertFalse(off()); self.assertEqual(tries(), '3')
        (self.d / 'pip_try').unlink()                              # 60 s lived through
        self.assertTrue(boot()); self.assertEqual(tries(), '1')
        (self.d / 'pip_try').unlink(); (self.d / 'pip_off').write_text('1')   # one an earlier version left
        self.assertFalse(boot()); self.assertFalse(boot()); self.assertTrue(boot())
        u = (BOOT.parent / 'usb.sh').read_text()
        self.assertIn('rm -f $c/pip_try $c/pip_off $c/cds_* $c/kick_* $c/voice/try', u[u.index('reboot_unit() {'):])

    def test_the_updates_copy_goes(self):
        # 상허니 (2027-01-02 14:09 "100mb가 줄었어"): what an update was installed from, 36 MB, is not kept; never while one runs
        import time
        up = self.tmp / 'up'; (up / 'CPA_own_v4.4/plugin').mkdir(parents=True); (up / 'mine').mkdir(); (up / 'installed').write_text('x'); (self.pl / 'usb.sh').write_text('x')
        e = dict(os.environ, CPM_DIR=str(self.d), CPM_PLUGIN_DIR=str(self.pl), CPM_LOG=str(self.log), CPM_UP=str(up))
        def boot(): subprocess.run(['ksh', str(BOOT)], env=e, check=True, stderr=subprocess.DEVNULL); time.sleep(1)
        (up / 'usb.lock').write_text('1'); boot(); self.assertTrue((up / 'CPA_own_v4.4').exists()); (up / 'usb.lock').unlink()
        (up / 'inst.lock').mkdir(); boot(); self.assertTrue((up / 'CPA_own_v4.4').exists()); (up / 'inst.lock').rmdir()
        boot(); self.assertEqual(sorted(p.name for p in up.iterdir()), ['installed', 'mine']); self.assertRegex(self.log.read_text(), r'room: \d+ KB free')

    def test_old_logs_go_after_an_update(self):
        # 상허니 (2027-01-02 14:11): files no version writes any more, and after an install the logs of earlier starts but for the newest
        import time
        up = self.tmp / 'up'; up.mkdir(); k = self.d / 'logs'; k.mkdir(exist_ok=True); (self.pl / 'usb.sh').write_text('x'); (up / 'upload').mkdir()
        e = dict(os.environ, CPM_DIR=str(self.d), CPM_PLUGIN_DIR=str(self.pl), CPM_LOG=str(self.log), CPM_UP=str(up))
        def boot(): subprocess.run(['ksh', str(BOOT)], env=e, check=True, stderr=subprocess.DEVNULL); time.sleep(1)
        for n in ('cpa-conn.log', 'cpa-conn.log.3', 'carplaymenu.log', 'carplaymenu.log.1', 'carplaymenu.log.2', 'carplaymenu.log.old', 'cpa-pip.log', 'cpa-pip.log.2', 'cpa-stall.log', 'cpa-stall.v59', 'other.log', 'note.txt', 'nexthud.log.3'): (k / n).write_text(n)
        for i in range(5): (up / ('rghook.log' + ('.%d' % i if i else ''))).write_text('x')
        boot()                                                     # boot.sh first turns each into the next number
        self.assertEqual(sorted(p.name for p in k.iterdir()), ['carplaymenu.log', 'carplaymenu.log.1', 'cpa-pip.log.1', 'cpa-stall.log', 'cpa-stall.v59', 'nexthud.log.3', 'note.txt', 'other.log'])
        self.assertEqual((k / 'carplaymenu.log.1').read_text(), 'carplaymenu.log'); self.assertEqual(sorted(p.name for p in up.iterdir()), ['rghook.log', 'rghook.log.1'])
        for i in range(5): boot()                                  # no update: the four before are kept as ever
        self.assertTrue((k / 'carplaymenu.log.4').exists()); (k / 'cpa-conn.log.1').write_text('x'); boot(); self.assertFalse((k / 'cpa-conn.log.1').exists())

    def test_pip_a_minute_late(self):
        (self.pl / 'hud_only').write_text('1'); (self.d / 'kombi_pip').write_text('1'); (self.pl / 'libcpprobe.so').write_text(''); (self.d / 'pip_try').write_text('3')
        e = dict(os.environ, CPM_DIR=str(self.d), CPM_PLUGIN_DIR=str(self.pl), CPM_LOG=str(self.log), CPM_PIP='1', CPM_PPID=str(self.tmp / 'pid'), CPM_PIP_LATE='2')
        subprocess.run(['ksh', str(BOOT)], env=e, check=True, stderr=subprocess.DEVNULL); import time
        try:
            self.assertEqual((self.d / 'pip_try').read_text().strip(), '3'); time.sleep(3); self.assertEqual((self.d / 'pip_try').read_text().strip(), '4')
        finally:
            k = (self.tmp / 'pid').read_text().strip(); subprocess.run(['pkill', '-P', k]); subprocess.run(['kill', k]); subprocess.run(['pkill', '-f', str(BOOT)])

    def test_v24_age(self):
        # car 2026-12-25 17:45:33: a state written a few ms after "now" was read closed the HUD for a second
        src = BOOT.parents[1] / 'src'
        (self.tmp / 'a.cpp').write_text('#include "piprules.h"\nusing piprules::ageMs;\nint main() { return !(ageMs(1000, 1003) == 0 && ageMs(9000, 1000) == 8000'
                                        ' && ageMs(5, 0xfffffff0u) == 21 && ageMs(20000, 1000) >= 15000); }\n')
        subprocess.run(['g++', '-w', '-I', str(src), '-o', str(self.tmp / 'a'), str(self.tmp / 'a.cpp')], check=True)
        subprocess.run([str(self.tmp / 'a')], check=True)
        t = (src / 'pipon.h').read_text()
        self.assertNotRegex(t, r'now - st?\.t\b')

    def test_garbage_count(self):
        (self.d / 'boot_strikes').write_text('x\n')
        self.boot()
        self.boot(good=True)
        self.assertEqual(self.strikes(), 1)


if __name__ == '__main__':
    unittest.main()
