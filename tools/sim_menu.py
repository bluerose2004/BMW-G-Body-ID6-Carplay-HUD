#!/usr/bin/env python3
"""The simulator's menu (menu.js) from the menu that goes into the car: python3 tools/sim_menu.py OUT.js"""
import json, sys, xml.etree.ElementTree as ET
from pathlib import Path
R = Path(__file__).resolve().parent.parent
T = {'__file__': str(R / 'src/texts.py')}; exec(compile((R / 'src/texts.py').read_text().split('LANGS')[0], 'texts', 'exec'), T)
t = (R / 'plugin/CarPlayMenu.xml').read_text(); app = ET.fromstring(t[t.index('<pluginApps'):]).find('pluginApp')
M = {m.get('id'): m for m in app.find('models')}; S = {s.get('id'): s for s in app.find('hmiStates')}
A = {a.get('id'): a.get('target') for a in app.find('actions') if a.tag == 'hmiAction'}
name = lambda m: T['KO'][int(M[m].get('textId'))]
out, todo = {}, ['20']
while todo:
    p = todo.pop(0)
    if p in out: continue
    rows = []
    for c in S[p].find('components'):
        if c.tag == 'separator': rows.append({'k': 'sep'}); continue
        if c.tag == 'label': rows.append({'k': 'label', 'n': name(c.get('model'))}); continue
        x = {'k': c.tag, 'n': name(c.get('textModel') or c.get('model'))}
        if c.get('previewModel'):
            pv = S[M[c.get('previewModel')].get('previewState')].find('components')
            x['d'] = name(pv[0].get('model'))
            if len(pv) > 1: x['pv'] = [{'n': name(q.get('textModel')), 'a': int(q.get('action'))} for q in pv[1:]]
        if c.get('action') in A: x['go'] = A[c.get('action')]; todo.append(x['go'])
        else: x['a'] = int(c.get('action'))
        rows.append(x)
    out[p] = {'t': name(S[p].get('textModel')), 'rows': rows}
Path(sys.argv[1]).write_text('// 차에 들어가는 메뉴 파일(CarPlayMenu.xml, 한국어 문구)에서 뽑은 내용\nconst MENU = ' + json.dumps(out, ensure_ascii=False, separators=(',', ':')) + ';\n')
