#!/usr/bin/env python3
"""[내 코드] 상허니 (2027-01-02 21:21 "회색 글씨 흰색으로 옵션이 선택 안됨. 설정 메뉴에 있는거 다 테스트 해봐")
The menu as it goes into the car, run on the PC: the built libCarPlayMenu.so (ARM) under unicorn, with a file system in memory and the HMI's PluginApp
stood in for. Every row of the menu file is pressed as the HMI would press it.   python3 tools/menu_run.py [hud|full]"""
import re, struct, sys, xml.etree.ElementTree as ET
from pathlib import Path
from elftools.elf.elffile import ELFFile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM, UC_HOOK_CODE, UcError
from unicorn.arm_const import *
R = Path(__file__).resolve().parent.parent
CFG = '/var/opt/hmi/data/rw/carplaymenu/'
BASE, STUB, HEAP, STACK, END = 0x10000000, 0x20000000, 0x30000000, 0x50000000, 0x2000F000


class Car:
    def __init__(self, so, files=None):
        self.fs = dict(files or {}); self.fds = {}; self.nfd = 3; self.heap = HEAP; self.actions, self.models, self.log, self.spawned = {}, {}, [], []; self.threads = []; self.ms = 0
        u = self.u = Uc(UC_ARCH_ARM, UC_MODE_ARM); e = ELFFile(open(so, 'rb'))
        u.mem_map(BASE, 0x400000); u.mem_map(STUB, 0x10000); u.mem_map(HEAP, 0x1000000); u.mem_map(STACK, 0x200000)
        for s in e.iter_segments():
            if s['p_type'] == 'PT_LOAD': u.mem_write(BASE + s['p_vaddr'], s.data())
        sym = e.get_section_by_name('.dynsym'); self.names = {}; at = {}
        for i, s in enumerate(sym.iter_symbols()):
            if s['st_shndx'] == 'SHN_UNDEF' and s.name: at[i] = STUB + 4 * i; self.names[STUB + 4 * i] = s.name
            else: at[i] = BASE + s['st_value']
            if s.name == 'pluginAppInfo': self.pai = BASE + s['st_value']
        for sec in e.iter_sections():
            if sec.name.startswith('.rel.'):
                for r in sec.iter_relocations():
                    a = BASE + r['r_offset']; t = r['r_info_type']; old = struct.unpack('<I', u.mem_read(a, 4))[0]
                    u.mem_write(a, struct.pack('<I', {23: BASE + old, 22: at[r['r_info_sym']], 21: at[r['r_info_sym']], 2: old + at[r['r_info_sym']]}[t] & 0xffffffff))
        u.reg_write(UC_ARM_REG_C1_C0_2, u.reg_read(UC_ARM_REG_C1_C0_2) | (0xf << 20)); u.reg_write(UC_ARM_REG_FPEXC, 0x40000000)
        u.hook_add(UC_HOOK_CODE, self.stub, begin=STUB, end=STUB + 0xffff)
        self.vt = self.alloc(400); self.app = self.call(struct.unpack('<I', u.mem_read(self.pai + 16, 4))[0], self.alloc(64), 0, self.alloc(64), self.alloc(64))
        vt = self.w(self.app); self.ok = self.call(self.oninit(vt), self.app)

    def oninit(self, vt):   # the one slot of the copied table that is not the base's: appOnInit
        d = [self.w(vt + 4 * i) for i in range(41)]; a = [x for x in d if x]; assert len(a) == 1, a; return a[0]

    def alloc(self, n): a = self.heap; self.heap += (n + 31) & ~15; return a
    def w(self, a): return struct.unpack('<I', self.u.mem_read(a, 4))[0]
    def s(self, a): b = bytes(self.u.mem_read(a, 1024)); return b[:b.index(0)].decode('utf8', 'replace')

    def call(self, f, *a):
        u = self.u; u.reg_write(UC_ARM_REG_SP, STACK + 0x1f0000); u.reg_write(UC_ARM_REG_LR, END)
        for r, v in zip((UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3), a): u.reg_write(r, v)
        u.emu_start(f, END, count=80000000); assert u.reg_read(UC_ARM_REG_PC) == END, 'did not come back'
        return u.reg_read(UC_ARM_REG_R0)

    def fmt(self, f, arg):
        def one(m):
            k = m.group(0)[-1]
            if k == '%': return '%'
            v = arg()
            if k == 's': return self.s(v) if v else '(null)'
            if k in 'di': v = v - (1 << 32) if v >> 31 else v
            return (m.group(0).replace('l', '').replace('z', '') % (chr(v) if k == 'c' else v)) if k != 'p' else hex(v)
        return re.sub(r'%[-0-9.+# ]*[lz]*[a-zA-Z%]', one, f)

    def stub(self, u, pc, size, _):
        n = self.names.get(pc)
        if n is None: return
        a = [u.reg_read(r) for r in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3)]; sp = u.reg_read(UC_ARM_REG_SP); ret = 0
        if n == 'memset': u.mem_write(a[0], bytes([a[1] & 255]) * a[2]) if a[2] else None; ret = a[0]
        elif n == 'memcpy': u.mem_write(a[0], bytes(u.mem_read(a[1], a[2]))) if a[2] else None; ret = a[0]
        elif n in ('malloc', 'calloc'): ret = self.alloc(a[0] * (a[1] if n == 'calloc' else 1))
        elif n == 'open':
            p = self.s(a[0]); fl = a[1]
            if p not in self.fs and not fl & 0x100: ret = -1
            else:
                if p not in self.fs or fl & 0x200: self.fs[p] = b''
                ret = self.nfd; self.nfd += 1; self.fds[ret] = [p, len(self.fs[p]) if fl & 8 else 0]
        elif n == 'write':
            d = bytes(u.mem_read(a[1], a[2])) if a[2] else b''; f = self.fds.get(a[0]); ret = a[2]
            if f: self.fs[f[0]] = self.fs.get(f[0], b'')[:f[1]] + d; f[1] += len(d); self.spawned += [d.decode().split()[2]] if d[:5] == b'USB1 ' else []
            if f and f[0] == '/dev/shmem/carplaymenu.log': self.log.append(d.decode('utf8', 'replace'))
        elif n == 'read':
            f = self.fds.get(a[0]); d = self.fs.get(f[0], b'')[f[1]:f[1] + a[2]] if f else b''; u.mem_write(a[1], d) if d else None; ret = len(d)
            if f: f[1] += len(d)
        elif n == 'lseek':
            f = self.fds.get(a[0]); ret = -1
            if f: f[1] = a[1] if a[2] == 0 else len(self.fs.get(f[0], b'')) + a[1]; ret = f[1]
        elif n == 'close': self.fds.pop(a[0], None)
        elif n == 'unlink': ret = 0 if self.fs.pop(self.s(a[0]), None) is not None else -1
        elif n == 'rename': p = self.fs.pop(self.s(a[0]), None); ret = -1 if p is None else 0; self.fs.update({self.s(a[1]): p} if p is not None else {})
        elif n == 'snprintf':
            k = [0]
            def arg(): k[0] += 1; return a[3] if k[0] == 1 else self.w(sp + 4 * (k[0] - 2))
            b = self.fmt(self.s(a[2]), arg).encode(); ret = len(b); u.mem_write(a[0], b[:max(0, a[1] - 1)] + b'\0') if a[1] else None
        elif n == 'clock_gettime': self.ms += 5; u.mem_write(a[1], struct.pack('<II', 1000 + self.ms // 1000, self.ms % 1000 * 1000000))
        elif n == 'spawnl':
            ret = 77
        elif n == 'pthread_create': self.threads.append((a[2], a[3]))
        elif n.startswith('_ZN3bmw9PluginAppC1'): u.mem_write(a[0], struct.pack('<I', self.vt + 8)); ret = a[0]
        elif 'addHandler' in n: self.actions[a[1]] = (self.w(a[2] + 4), self.w(a[2]))
        elif 'updateModel' in n: self.models[a[1]] = bool(a[2] & 255)
        elif n.endswith('6onInitEv'): ret = 1
        u.reg_write(UC_ARM_REG_R0, ret & 0xffffffff); u.reg_write(UC_ARM_REG_PC, u.reg_read(UC_ARM_REG_LR))

    def press(self, act):
        f, o = self.actions[act]; self.log.clear(); self.spawned.clear(); return self.call(f, o, self.alloc(64))

    def work(self, act):
        """what a row that runs something asks usb.sh for"""
        self.threads.clear(); self.press(act); f, a = self.threads[-1]; u = self.u; u.reg_write(UC_ARM_REG_SP, STACK + 0x1f0000); u.reg_write(UC_ARM_REG_LR, END)
        u.reg_write(UC_ARM_REG_R0, a); u.emu_start(f, END, count=5000000); return self.spawned[0] if self.spawned else None

    def settings(self): return {k for k in self.fs if k.startswith(CFG) and '/logs/' not in k}


def rows(xml):
    """(kind, name, action, model) of every row, in the menu's own order"""
    T = {'__file__': str(R / 'src/texts.py')}; exec(compile((R / 'src/texts.py').read_text().split('LANGS')[0], 'texts', 'exec'), T)
    t = Path(xml).read_text(); app = ET.fromstring(t[t.index('<pluginApps'):]).find('pluginApp'); M = {m.get('id'): m for m in app.find('models')}
    for s in app.find('hmiStates'):
        for c in s.find('components'):
            if c.tag in ('checkbox', 'radiobutton'): yield c.tag, T['KO'][int(M[c.get('textModel')].get('textId'))], int(c.get('action')), int(c.get('model')), s.get('id')


def main(kind='hud'):
    x = '-hud' if kind == 'hud' else ''; so, xml = R / f'plugin/libCarPlayMenu{x}.so', R / f'plugin/CarPlayMenu{x}.xml'
    c = Car(so); bad = 0
    for k, n, act, model, st in rows(xml):
        if act not in c.actions: print('XX 누르면 받을 곳이 없음 ', act, n); bad += 1; continue
        a = c.models.get(model); f0 = c.settings(); c.press(act); b = c.models.get(model); f1 = c.settings(); l1 = ' '.join(c.log).split('CarPlayMenu: ')[-1].strip()
        again = Car(so, c.fs).models.get(model); c.press(act); d = c.models.get(model)
        good = a is not None and ((k == 'checkbox' and b != a and d == a and again == b and f0 != f1) or (k == 'radiobutton' and b and d and again))
        print('OK ' if good else '-- ', act, n, a, b, 'restart:', again, 'back:', d, '|', sorted(x[len(CFG):] for x in f0 ^ f1), '|', l1[:100], c.spawned)
    for act in (151, 155, 196, 2210, 2050, 2040): print('--> ', act, Car(so).work(act))
    return bad


if __name__ == '__main__': sys.exit(1 if main(*sys.argv[1:2]) else 0)
