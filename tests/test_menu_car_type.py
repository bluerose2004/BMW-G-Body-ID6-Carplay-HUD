"""1.4.0: "Car and HUD type" (in the main menu since 1.4.2, in "Setup" since CPA_own v1.5; "MINI + HUD" since 1.5.3, ghackt issue
#45, CPA_own ids 163/164). The menu XMLs, the plugin's
table (cpm.cpp kCars), the texts and hud.h's words agree."""
import re, subprocess, sys, tempfile, unittest, zipfile
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def app_of(path):
    t = path.read_text()
    return ET.fromstring(t[t.index('<pluginApps'):]).find('pluginApp')


class MenuCarType(unittest.TestCase):
    def cars(self):
        cpm = (ROOT / 'src' / 'cpm.cpp').read_text()
        block = cpm[cpm.index('const CarType kCars[kNCars] = {'):]
        block = block[:block.index('};')]
        return [(int(a), int(m), w, l) for a, m, w, l in re.findall(r'\{ (\d+), (\d+), "([^"]+)", "([^"]+)" \}', block)]

    def test_table(self):
        self.assertEqual([c[2] for c in self.cars()], ['auto', '6wa', '6wb', '6wb_hud', 'mini', 'mini_hud', 'g_series'])  # v1.9.01: G series
        self.assertIn('const int kNCars = 7;', (ROOT / 'src' / 'cpm.cpp').read_text())

    def test_both_menus_have_the_submenu(self):
        for f in ('CarPlayMenu.xml', 'CarPlayMenu-hud.xml'):
            app = app_of(ROOT / 'plugin' / f)
            main = app.find("hmiStates/hmiState[@id='20']/components")
            setup = app.find("hmiStates/hmiState[@id='159']/components")
            self.assertNotIn('120', [c.get('action') for c in main], f)          # v1.5: not in the main menu any more
            acts = [c.get('action') for c in setup]
            self.assertEqual(len(acts), 4, f)          # v4.1: Setup = its four groups; the car type in Common settings
            common = app.find("hmiStates/hmiState[@id='1901']/components")
            self.assertIn('120', [c.get('action') for c in common], f)       # v1.5: Setup > Car and HUD type > (v1.9.09: Debug logs > gone, one row in Setup)
            self.assertIn('161', [c.get('action') for c in main], f)             # Setup >
            self.assertEqual(app.find("actions/hmiAction[@id='161']").get('target'), '159', f)
            self.assertEqual(app.find("actions/hmiAction[@id='120']").get('target'), '121', f)
            radios = app.find("hmiStates/hmiState[@id='121']/components").findall('radiobutton')
            got = [(int(r.get('action')), int(r.get('model'))) for r in radios]
            cars = [(a, m) for a, m, _, _ in self.cars()]
            self.assertEqual(got, [c for c in cars if c[0] == 246], f)  # v2.3: G series only in the list
            for a, m, _, _ in [c for c in self.cars() if c[0] == 246]:  # v2.3: G series only
                self.assertIsNotNone(app.find("actions/raAction[@id='%d']" % a), f)
                self.assertIsNotNone(app.find("models/raBoolModel[@id='%d']" % m), f)

    def test_texts_in_every_language(self):
        with tempfile.TemporaryDirectory() as d:
            out = Path(d, 't.zip')
            subprocess.run([sys.executable, '-I', str(ROOT / 'src' / 'texts.py'), str(out)], check=True)
            with zipfile.ZipFile(out) as z:
                for n in z.namelist():
                    body = z.read(n).decode('utf-8')
                    for i in list(range(26, 32)) + [33, 36, 37, 45, 59, 60, 61, 62]:  # v1.5: 32 (Restart CarPlay), 40 (lane row) gone; v1.8.03: 38, 39 gone
                        self.assertRegex(body, r'(?m)^%d=.+$' % i, n)
        app = app_of(ROOT / 'plugin' / 'CarPlayMenu.xml')
        tid = {int(m.get('id')): int(m.get('textId')) for m in app.find('models') if m.get('textId')}
        radios = app.find("hmiStates/hmiState[@id='121']/components").findall('radiobutton')
        self.assertEqual([tid[int(r.get('textModel'))] for r in radios], [63])  # v2.3: G series only

    def test_main_page_rows(self):
        # one Media/Radio entry only; v1.5.03: "Restart CarPlay" (144) taken out (car: it ended CarPlay, no new session came)
        for f in ('CarPlayMenu.xml', 'CarPlayMenu-hud.xml'):
            t = (ROOT / 'plugin' / f).read_text()
            apps = ET.fromstring(t[t.index('<pluginApps'):]).findall('pluginApp')
            self.assertEqual(len(apps), 1, f)
            self.assertIsNone(apps[0].get('entryButtonFocusID'), f)
            self.assertNotIn('action="144"', t, f)
            self.assertNotIn('id="179"', t, f)
        app = app_of(ROOT / 'plugin' / 'CarPlayMenu.xml')
        comps = list(app.find("hmiStates/hmiState[@id='20']/components"))
        acts = [c.get('action') for c in comps]
        # v1.5.02: Full-screen, directions in HUD, > Setup, Copy logs, Install update, Restart head unit, > Tests,
        # > iDrive control, Restart to apply
        # v1.5: no Tests; v1.6: no Restart to apply (9); v1.9.09: separators (no action) before Copy logs and Restart head unit
        self.assertEqual(acts, ['5', '8', '161', None, '151', '155', None, '196', '40', '207'])
        r = comps[acts.index('196')]                         # v1.5.02: Restart head unit, a square like the USB rows
        self.assertEqual((r.tag, r.get('id'), r.get('model'), r.get('textModel')), ('checkbox', '199', '197', '198'))
        hud = app_of(ROOT / 'plugin' / 'CarPlayMenu-hud.xml')
        self.assertEqual([c.get('action') for c in hud.find("hmiStates/hmiState[@id='20']/components")],
                         ['8', '161', None, '151', '155', None, '196', '207'])  # v1.5: Restart head unit in both menus, no Tests
        self.assertEqual([c.get('action') for c in hud.find("hmiStates/hmiState[@id='159']/components")],
['1947', '1954', '770', '780'])  # v4.1: guidance modes, common, usual mode, AR mode
        for page, rows in (('1900', ['1910', '1920', '1930']), ('1902', ['760', '672', '2120']), ('1913', ['830', '822', '2130']), ('1923', ['838', '846']),
                           ('1901', [None, '798', '2012', '568', '572', '654', None, '806', '628', '2230', None, '636', '664', '644', None, '120', '147', '2220', '2200', '2030']), ('2204', ['2210']), ('2034', ['2050', '2040']),
                           ('772', [None, '556', '2070', '2080', '2090', '680', '688', '696', '576', None, '560', '612', '620', '704', None, '564', '604']),
                           ('782', [None, '712', '2004', '720', '1996', '736', '744', None, '752', '2060', '2100', '2110', None, '728', '814', '1970'])):
            for a in (app, hud):
                self.assertEqual([c.get('action') for c in a.find("hmiStates/hmiState[@id='%s']/components" % page)], rows)  # v5.1, v5.3, v5.8 (no songcap)  # v1.8.03: the four options; v1.9.09: header, Debug log; v1.9.16; v1.9.18: no night colours
        cpm = (ROOT / 'src' / 'cpm.cpp').read_text()
        self.assertNotIn('onRestartCarPlay', cpm)
        self.assertNotIn('kModelRestartCarPlay', cpm)

    def test_one_debug_log_row(self):
        # v1.9.09 (the owner, 2026-12-13): one "Debug log" row at the end of Setup for both logs (debug_log, and hud_debug follows
        # it in cpm.cpp); the Debug logs page (81) and its HUD debug log row are gone from both menus
        for f in ('CarPlayMenu.xml', 'CarPlayMenu-hud.xml'):
            app = app_of(ROOT / 'plugin' / f)
            self.assertIsNone(app.find("hmiStates/hmiState[@id='81']"), f)
            rows = [(c.tag, c.get('action')) for c in app.find("hmiStates/hmiState[@id='1901']/components")]
            self.assertEqual(rows[-4:], [('checkbox', '147'), ('checkbox', '2220'), ('button', '2200'), ('button', '2030')], f)   # v5.1: Remove the program under it; v4.4: Go back
            self.assertNotIn('action="108"', ET.tostring(app.find('hmiStates'), encoding='unicode'), f)
        cpm = (ROOT / 'src' / 'cpm.cpp').read_text()
        self.assertIn('{ "debug_log", 147, 148, "CarPlay debug log", false }', cpm)
        t = cpm[cpm.index('if (i == OPT_DBG) {'):]
        self.assertIn('optPath(OPT_HUDDBG', t[:t.index('return true;')])

    def test_every_row_has_a_description(self):
        # v1.9.09: every row's previewModel is an raPreviewModel of a page with one label, in both menus
        for f in ('CarPlayMenu.xml', 'CarPlayMenu-hud.xml'):  # v1.9.18: no Tests folder (-hud-tests.xml)
            app = app_of(ROOT / 'plugin' / f)
            models = {m.get('id'): m for m in app.find('models')}
            states = {s.get('id'): s for s in app.find('hmiStates')}
            choice = {c.get('id') for s in ('1903', '1914', '1924') for c in states[s].find('components')}
            for st in app.find('hmiStates'):
                for c in st.find('components'):
                    if c.tag not in ('checkbox', 'radiobutton', 'button') or st.get('id') == '50' or c.get('id') in choice:  # v4.1: the radio rows shown beside a mode's row
                        continue
                    pv = models.get(c.get('previewModel'))
                    self.assertIsNotNone(pv, '%s: %s %s' % (f, c.tag, c.get('id')))
                    self.assertEqual(pv.tag, 'raPreviewModel')
                    page = states[pv.get('previewState')]
                    if c.get('action') in ('1910', '1920', '1930'):   # v4.1: directions, no route, parked: the choice of now
                        target = app.find("actions/hmiAction[@id='%s']" % c.get('action')).get('target')
                        shown = [(x.tag, x.get('action'), x.get('model')) for x in page.find('components') if x.tag != 'label']
                        self.assertEqual(shown, [(x.tag, x.get('action'), x.get('model')) for x in states[target].find('components')])
                        self.assertEqual([t for t, _, _ in shown], ['radiobutton'] * (2 if c.get('action') == '1930' else 3))   # v4.3: the mini map mode
                        continue
                    self.assertEqual([x.tag for x in page.find('components')], ['label'])

    def test_ids_once_and_no_pages_to_read(self):
        # v4.1 (the owner, 2026-12-27 16:04): no pages to read any more
        for f in ('CarPlayMenu.xml', 'CarPlayMenu-hud.xml'):
            app = app_of(ROOT / 'plugin' / f)
            ids = [e.get('id') for e in app.iter() if e.get('id') and e.tag != 'property']
            self.assertEqual(len(ids), len(set(ids)), f)
            self.assertNotIn('1400', ids)

    def test_korean_texts_for_a_korean_head_unit_only(self):
        # v1.9.09: ko-KR.txt and ko.txt in Korean (every id there), every other language in English
        import zipfile
        with tempfile.TemporaryDirectory() as d:
            out = Path(d, 't.zip')
            subprocess.run([sys.executable, '-I', str(ROOT / 'src' / 'texts.py'), str(out)], check=True)
            z = zipfile.ZipFile(out)
            en = dict(l.split('=', 1) for l in z.read('en-US.txt').decode().splitlines())
            for k in ('ko-KR.txt', 'ko.txt'):
                ko = dict(l.split('=', 1) for l in z.read(k).decode().splitlines())
                self.assertEqual(set(ko), set(en))
                self.assertEqual(ko['1'], 'CarPlay 고급 설정')
                self.assertEqual(ko['33'], '디버그 로그')
            self.assertEqual(en['33'], 'Debug log')
            self.assertEqual(z.read('de.txt'), z.read('en-US.txt'))

    def test_hud_reads_the_same_words(self):
        hud = (ROOT / 'src' / 'hud.h').read_text()
        rc = hud[hud.index('void readCar() {'):]
        rc = rc[:rc.index('\n}\n')]
        for w in ('6wb_hud', '6wb', '6wa', 'mini_hud', 'mini'):
            self.assertIn('wordIs(w, "%s")' % w, rc)
        self.assertLess(rc.index('"6wb_hud"'), rc.index('"6wb")'))   # the longer word first (wordIs matches a prefix)
        self.assertLess(rc.index('"mini_hud"'), rc.index('"mini")'))

    def test_setup_rows(self):  # CPA_own v1.5
        for f in ('CarPlayMenu.xml', 'CarPlayMenu-hud.xml'):
            app = app_of(ROOT / 'plugin' / f)
            rows = [(c.tag, c.get('action'), c.get('model')) for c in app.find("hmiStates/hmiState[@id='159']/components")]
            # v5.1: the MOST HUD rows, the KOMBI idle rows and the probes out (the PiP replaces them); signal log, nav dump, PiP stay
            # v2.9: usual or AR mode, each with a list of its own
            self.assertEqual([r[:2] for r in rows], [('button', '1947'), ('button', '1954'), ('button', '770'), ('button', '780')], f)  # v4.1: the four groups

    def test_folder_buttons_have_arrows(self):  # v1.5.02: "> Name" on the button, the page's title without it
        app = app_of(ROOT / 'plugin' / 'CarPlayMenu.xml')
        tid = {int(m.get('id')): int(m.get('textId')) for m in app.find('models') if m.get('textId')}
        texts = {}
        exec(compile((ROOT / 'src' / 'texts.py').read_text().split('LANGS')[0], 'texts', 'exec'), texts)
        T = texts['TEXTS']
        for st in app.find('hmiStates'):
            for c in st.find('components'):
                if c.tag != 'button' or c.get('action') == '9':
                    continue
                target = app.find("actions/hmiAction[@id='%s']" % c.get('action')).get('target')
                page = app.find("hmiStates/hmiState[@id='%s']" % target)
                title = T[tid[int(page.get('textModel'))]]
                if 1401 <= int(target) <= 1405:  # v3.2: the pages to read, opened from several places
                    continue
                self.assertEqual(T[tid[int(c.get('model'))]], '> ' + title, c.get('id'))
                self.assertFalse(title.startswith('>'), title)
        cpm = (ROOT / 'src' / 'cpm.cpp').read_text()
        self.assertNotIn('"hud_lane_row", 175', cpm)                          # v1.5: the lane row taken out
        for f in ('CarPlayMenu.xml', 'CarPlayMenu-hud.xml'):                  # v1.5: the test builds' Tests folder too
            x = (ROOT / 'plugin' / f).read_text()
            for gone in ('action="175"', 'action="181"', 'action="183"', 'action="186"', 'action="189"', 'id="180"'):
                self.assertNotIn(gone, x, f)

    def test_descriptions_read_at_once(self):
        # v4.1 (the owner, 2026-12-27 16:04): no pages to read any more; what stands beside a row is the whole text, short enough to fit
        T = {'__file__': str(ROOT / 'src' / 'texts.py')}
        exec(compile((ROOT / 'src' / 'texts.py').read_text().split('LANGS')[0], 'texts', 'exec'), T)
        app = app_of(ROOT / 'plugin' / 'CarPlayMenu.xml')
        M = {m.get('id'): m for m in app.find('models')}; S = {x.get('id'): x for x in app.find('hmiStates')}
        for st in ('20', '159', '1900', '1901', '1902', '1913', '1923', '772', '782', '121', '2034', '2204'):
            for c in S[st].find('components'):
                if c.get('previewModel') is None: continue
                for x in S[M[c.get('previewModel')].get('previewState')].find('components'):
                    if x.tag != 'label': continue
                    t = int(M[x.get('model')].get('textId'))
                    self.assertLessEqual(len(T['KO'][t]) if t != 360 else sum(1 if '가' <= q <= '힣' else .6 for q in T['KO'][t]), 66, T['KO'][t])   # v4.4: 360, the licence: Latin letters, narrower
                    self.assertLessEqual(len(T['TEXTS'][t]), 112, T['TEXTS'][t])
        self.assertIn('늦게', T['KO'][275])     # 16:05: the turns shown early say why

    def test_version_in_the_menu(self):
        v = (ROOT / 'VERSION').read_text().strip()
        self.assertRegex(v, r'^\d+\.\d+$')
        for lang in ('ko-KR.txt', 'en-US.txt'):
            t = zipfile.ZipFile(ROOT / 'plugin' / 'CarPlayMenu_ALL_Texts.zip').read(lang).decode()
            self.assertRegex(t, r'(?m)^53=.*CPA_own v%s$' % re.escape(v))
        for f, w in (('src/pipon.h', 'loop start (v%s)' % v), ('src/kombi.h', v)):
            self.assertIn(w, (ROOT / f).read_text())

    def test_options_in_the_order_of_their_names(self):
        # v3.1: enum, g_options and the handler list go by the same index (solo and idle AR were swapped in v4.5 to v3.0)
        s = re.sub(r'//.*', '', (ROOT / 'src' / 'cpm.cpp').read_text())
        head = s[:s.index('Option g_options[OPT_N]')]
        names = [n for n in re.findall(r'\bOPT_\w+', head[head.rindex('enum'):]) if n != 'OPT_N']
        tab = s[s.index('Option g_options[OPT_N]'):]
        files = re.findall(r'^\s*\{ "(\w+)", \d+, \d+,', tab[:tab.index('\n};')], re.M)
        self.assertEqual(len(names), len(files))
        got = dict(zip(names, files))
        for n, f in (('OPT_PIPAR', 'kombi_pip_ar'), ('OPT_LEAD', 'kombi_lead_off'), ('OPT_SOLO', 'kombi_solo_off'), ('OPT_IDROAD', 'kombi_idle_ar'),
                     ('OPT_PARKROAD', 'kombi_park_ar'), ('OPT_ARBEND', 'kombi_ar_bend_off'), ('OPT_ARROAD', 'kombi_ar_road_off'), ('OPT_BELOW', 'kombi_lanes_below'), ('OPT_ARLINE', 'kombi_ar_line'), ('OPT_TURN70', 'kombi_pip_turn_small'), ('OPT_VOICE', 'kombi_voice')):
            self.assertEqual(got[n], f)
        self.assertRegex(s, r'onRowLEAD, onRowSOLO, onIdleAr, onParkAr, onRowARBEND, onRowARROAD, onRowARSIDE, onRowBELOW, onRowARLINE, onRowTURN70, onRowMAPEND, onRowMAPTURN, onRowARMAPEND, onRowARMAPTURN, onPipMap, onIdleMap, onRowWHITE \}')


if __name__ == '__main__':
    unittest.main()
