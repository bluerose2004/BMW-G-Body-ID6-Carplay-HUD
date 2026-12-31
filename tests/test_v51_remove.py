"""v5.1, 상허니: the menu's "Remove the program": usb.sh remove runs the real installer's uninstall in test_installer.py's fake unit; afterwards the
unit's own files are as from the factory and nothing of ours is left; anything failing leaves everything as it was."""
import importlib.util, shutil, subprocess, unittest
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('ti', ROOT / 'tests/test_installer.py'); ti = importlib.util.module_from_spec(spec); spec.loader.exec_module(ti)
KSH = shutil.which('ksh')

@unittest.skipUnless(KSH, 'no ksh')
class Remove(ti.Base, unittest.TestCase):
    SHELL = KSH
    def setUp(self):
        super().setUp()
        r = self.root
        self.p['HMI_VERSION_FILE'].write_bytes(b'NBTEvo_ID5_2403_Release-ID5_2403-525-2403A-Build-1')
        self.factory = {k: self.p[k].read_bytes() for k in ('START_SCREEN', 'MMIPOD', 'CONNECTIVITY', 'CARPLAY_INI', 'LAYOUT', 'LAYOUT_COMMON_ID5')}
        pay = self.payload()
        t = self.script.read_text(); k = '    rm -f "$1" || return 1\n'; assert t.count(k) == 1
        # a path-manager link gone = the file under it seen again
        (pay / 'remover.sh').write_text(t.replace(k, k + '    [ ! -f "$1.factory" ] || mv "$1.factory" "$1"\n'))
        self.run_script('install', '--payload', str(pay), '--kind', 'id6', '--mode', 'hud', '--yes')
        # as after a boot: mm-ipod and Connectivity covered by links; a second install's backup; the package's copy; logs; NBT-AAD beside us
        for k, n in (('MMIPOD', 'mm-ipod'), ('CONNECTIVITY', 'voice')):
            Path(str(self.p[k]) + '.factory').write_bytes(self.factory[k])
            self.p[k].unlink(); self.p[k].symlink_to(self.p['SETTINGS'] / n)
        self.dest = r / 'fs/sda1/opt/cpa-own'; (self.dest / 'CPA_own_v5.1/plugin').mkdir(parents=True)
        (self.p['SETTINGS'] / 'logs').mkdir(exist_ok=True); (self.p['SETTINGS'] / 'logs/carplaymenu.log').write_text('x')
        self.p['NBT_AAD_PLUGIN'].mkdir(parents=True); (self.p['NBT_AAD_PLUGIN'] / 'a').write_text('theirs')
        (r / 'mnt/umass0').mkdir(parents=True); (r / 'var/iap').mkdir(parents=True, exist_ok=True); (r / 'var/iap/rghook.log').write_text('x')
    def remove(self, **env):
        r = self.root; u = (ROOT / 'plugin/usb.sh').read_text()
        for p in ('/dev/shmem', '/mnt/umass', '/var/iap', '/fs/sda1', '/var/opt/hmi', '/var/opt/carplay-advanced-upload'): u = u.replace(p, str(r) + p)
        u = u.replace('PATH=/bin:/usr/bin:/sbin:/usr/sbin:/proc/boot:$PATH', 'PATH=$PATH').replace('sh $RM uninstall', KSH + ' $RM uninstall')
        (r / 'usb.sh').write_text(u); (r / 'dev/shmem').mkdir(parents=True, exist_ok=True)
        e = dict(self.env, USB_SS=str(self.p['START_SCREEN']), USB_MMI=str(self.p['MMIPOD']), USB_CONN=str(self.p['CONNECTIVITY']), USB_BK=str(self.p['BACKUPS']),
                 USB_ONOFF_BINS=str(self.bin / 'OnOffDSICommander'), USB_REBOOT_WAIT='0', **env)
        subprocess.run([KSH, str(r / 'usb.sh'), 'remove', 'mm-ipod'], env=e, capture_output=True, text=True, timeout=60)
        return (r / 'dev/shmem/carplaymenu-usb.log').read_text()
    def test_all_gone_and_factory(self):
        self.assertIn(b'CarPlayMenu boot hook', self.p['START_SCREEN'].read_bytes())
        log = self.remove()
        self.assertIn('ok removed', log, log)
        for k, b in self.factory.items():
            self.assertFalse(self.p[k].is_symlink(), k); self.assertEqual(self.p[k].read_bytes(), b, k)
        for k in ('PLUGIN', 'SETTINGS', 'BACKUPS', 'LOCK'): self.assertFalse(self.p[k].exists(), k)
        self.assertFalse(self.dest.exists()); self.assertFalse((self.root / 'var/iap/rghook.log').exists())
        self.assertEqual((self.p['NBT_AAD_PLUGIN'] / 'a').read_text(), 'theirs')
        self.assertIn('appreset', self.calls_file.read_text())                       # and the unit restarts
        self.assertEqual(len(list((self.root / 'mnt/umass0').glob('cpa_*_remove.log'))), 1)
        left = [str(q) for q in self.root.rglob('*') if 'carplaymenu' in q.name.lower() and 'dev/shmem' not in str(q) and self.root / 'plugin' not in q.parents]   # (plugin/: the stick's)
        self.assertEqual(left, [])
    def test_the_map_and_every_log_go(self):   # v4.3, 상허니 (2026-12-31 12:21 "삭제기능을 사용하면 지도까지 모두 삭제 되는거 맞지? 오래된 로그도")
        logs = ('carplaymenu.log', 'carplaymenu.log.1', 'cpa-pip.log', 'cpa-pip.log.4', 'rghook.log.2', 'cpa-stall.log.1')
        maps = [self.p['PLUGIN'] / 'roadkind.bin', self.dest / 'CPA_own_v5.1/plugin/roadkind.bin'] + [d / 'plugin/roadkind.bin' for d in self.p['BACKUPS'].iterdir() if d.is_dir() and d.name != 'originals']
        self.assertGreaterEqual(len(maps), 3)                                        # in use, the package's copy, the backup
        for m in maps: m.parent.mkdir(parents=True, exist_ok=True); m.write_bytes(b'RKD2' + b'm' * 50000)
        for n in logs: (self.p['SETTINGS'] / 'logs' / n).write_text('old')
        for n in ('', '.1', '.2', '.3', '.4'): (self.root / ('var/iap/rghook.log' + n)).write_text('old')
        self.assertIn('ok removed', self.remove())
        left = [str(q) for q in self.root.rglob('*') if q.is_file() and (q.name == 'roadkind.bin' or q.name in logs or q.name.startswith('rghook.log')) and 'dev/shmem' not in str(q) and self.root / 'plugin' not in q.parents]
        self.assertEqual(left, [])
    def test_failing_changes_nothing(self):
        before = self.p['START_SCREEN'].read_bytes()
        self.p['START_SCREEN'].write_bytes(before + before)                          # two hook lines: the installer refuses
        log = self.remove()
        self.assertIn('fail not removed', log); self.assertNotIn('ok removed', log)
        self.assertEqual(self.p['START_SCREEN'].read_bytes(), before + before)
        for k in ('PLUGIN', 'SETTINGS', 'BACKUPS'): self.assertTrue(self.p[k].exists(), k)
        self.assertTrue(self.dest.exists()); self.assertNotIn('appreset', self.calls_file.read_text() if self.calls_file.exists() else '')
    def test_failing_in_the_middle_puts_all_back(self):
        # the switch of start_screen.sh fails after the plugin and the settings were moved away
        self.stub('mv', 'case "$*" in *.start_screen.sh.carplay-advanced*) exit 1 ;; esac; exec /bin/mv "$@"')
        before = self.p['START_SCREEN'].read_bytes()
        log = self.remove()
        self.assertIn('fail not removed', log)
        self.assertEqual(self.p['START_SCREEN'].read_bytes(), before)
        self.assertTrue((self.p['PLUGIN'] / 'usb.sh').exists()); self.assertTrue((self.p['SETTINGS'] / 'logs/carplaymenu.log').exists())
        self.assertNotIn('appreset', self.calls_file.read_text() if self.calls_file.exists() else '')
    def test_without_the_remover_nothing(self):
        (self.p['PLUGIN'] / 'remover.sh').unlink()
        self.assertIn('nothing removed', self.remove()); self.assertTrue(self.p['PLUGIN'].exists())
    def test_kept_originals_where_the_car_differs(self):
        # a software update since the first install: that file is the car's now, the old original stays kept
        f = Path(str(self.p['MMIPOD']) + '.factory'); f.write_bytes(f.read_bytes() + b'newer')
        log = self.remove()
        self.assertIn('ok removed', log); self.assertIn('not as the original', log)
        self.assertTrue(self.p['MMIPOD'].read_bytes().endswith(b'newer')); self.assertEqual([q.name for q in self.p['BACKUPS'].iterdir()], ['originals'])
        self.assertFalse(self.p['PLUGIN'].exists())
    def test_menu(self):
        x = (ROOT / 'plugin/CarPlayMenu-hud.xml').read_text(); c = (ROOT / 'src/cpm.cpp').read_text()
        self.assertLess(x.index('action="147" id="150"'), x.index('action="2030" id="2031"'))   # under Debug log
        self.assertIn('<hmiAction id="2030" target="2034"', x); self.assertIn('action="2040"', x); self.assertIn('kActRemove = 2040, kModelRemove = 2041', c)
        self.assertIn('if (!carStands())', c[c.index('bool onRemove('):][:200])
        self.assertEqual((ROOT / 'plugin/remover.sh').read_text(), (ROOT / 'carplay-advanced.sh').read_text())
        self.assertIn('"USB1 remove"', (ROOT / 'plugin/boot.sh').read_text())
del ti.Base
if __name__ == '__main__': unittest.main()
