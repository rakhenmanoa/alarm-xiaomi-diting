#!/usr/bin/python3 -I
"""Réglages de l'IPE calculés par le code de CamX, à partir du fichier de réglage du capteur :
netteté (ASF 3.4.1, IPEASF341Titan680) et débruitage (HNR 1.0.1, IPEHNR101Titan680).

  camx-ipe.py asf|hnr camera.qcom.so TUNED.bin --liste
  camx-ipe.py asf|hnr camera.qcom.so TUNED.bin --gain 4 [--instance N] [--taille 4096x3072] [-v]
  camx-ipe.py tout    camera.qcom.so TUNED.bin --gain 4 --instance N -o reglage.bin [--sans asf|hnr]

`tout -o` écrit les entrées « tuning » du pilote (camss-ipe.c), pour ipe-striping.py --reglage
ou pour le contrôle V4L2 « IPE Tuning ».

Méthode : la région du fichier de réglage est interpolée selon le gain, puis
IPEASF341CalculateSetting (ou IPEHNR101CalculateSetting) de camera.qcom.so est exécuté dans
unicorn, avec PackIQRegisterSetting ; CreateCmdList ensuite, dont les appels à WriteRegRange et
WriteDMI sont interceptés : (registre, valeurs) et (registre DMI, table, valeurs).

Ni camera.qcom.so ni le fichier de réglage ne vont dans le dépôt ; les valeurs produites
viennent du réglage du fabricant : les garder en local.
Dépendances : pip install unicorn pyelftools"""
import argparse, collections, importlib.util, math, os, struct, sys
from unicorn import UC_HOOK_CODE, UC_HOOK_MEM_READ, UC_HOOK_MEM_UNMAPPED
from unicorn.arm64_const import *

ICI = os.path.dirname(os.path.abspath(__file__))
def charger(nom, fichier):
    spec = importlib.util.spec_from_file_location(nom, os.path.join(ICI, fichier))
    m = importlib.util.module_from_spec(spec); spec.loader.exec_module(m); return m
abf = charger('camx_abf', 'camx-abf.py')
strip, cc13 = abf.strip, abf.cc13
B = strip.BASE

WRITE_REGS, WRITE_DMI, POPULATE = 0x1295788, 0x1295f38, 0x91c568
JOURNAL = 0x13cffe0
FONCTIONS = 0x13d3820            # table des fonctions de calcul de CamX
MODULES = {
    'asf': dict(noeud='asf34_ipe_v2', mots=1009, calcul=0x95b148, objet=0xc9d0c0, commandes=0xc9d238,
                f_interp=0xa0, f_hw=0xa8, hw=0xd401a8, region=0x80, tables=0x2044, cfg=48),
    'hnr': dict(noeud='hnr10_ipe_v2', mots=227, calcul=0x943560, objet=0xcb3c00, commandes=0xcb4030,
                f_interp=0x520, f_hw=0x528, hw=0xd5ac68, region=0x40, tables=0x400, cfg=48),
}


class Emu(abf.Emu):
    """Sorties interceptées : self.regs [(adresse, [u32])], self.dmi [(adresse, table, octets)]"""
    def __init__(self, *a, **k):
        super().__init__(*a, **k)
        self.regs, self.dmi = [], []
        self.remplace(WRITE_REGS, self._regs); self.remplace(WRITE_DMI, self._dmi)
        self.remplace(POPULATE, lambda: 0)
        # réglages de journalisation de CamX (GOT, relocalisations APS2 non lues) : muets
        for g, v in ((JOURNAL, 0), (JOURNAL + 8, 0), (JOURNAL + 16, 1)):
            self.u.mem_write(B + g, struct.pack('<Q', self.put(struct.pack('<I', v) + bytes(0x200))))

    def remplace(self, adresse, f):
        def crochet(u, a, n, _):
            u.reg_write(UC_ARM64_REG_X0, f() & 0xffffffffffffffff)
            u.reg_write(UC_ARM64_REG_PC, u.reg_read(UC_ARM64_REG_LR))
        self.u.hook_add(UC_HOOK_CODE, crochet, begin=B + adresse, end=B + adresse)

    def _regs(self):
        _, reg, n, p = (self.u.reg_read(UC_ARM64_REG_X0 + i) for i in range(4))
        n &= 0xffffffff
        self.regs.append((reg & 0xffffffff, list(struct.unpack(f'<{n}I', self.u.mem_read(p, 4 * n)))))
        return 0

    def _dmi(self):
        _, reg, t, p, off, n = (self.u.reg_read(UC_ARM64_REG_X0 + i) for i in range(6))
        off &= 0xffffffff; n &= 0xffffffff
        self.dmi.append((reg & 0xffffffff, t & 0xff, off, n))
        return 0

    def _hook(self, u, addr, size, _):
        name = self.stubs.get(addr)
        if name in ('_Znwm', '_ZnwmRKSt9nothrow_t', '_Z10CamxCallocmjiiPKcj'):
            r = self.alloc(u.reg_read(UC_ARM64_REG_X0))
        elif name in ('_ZdlPv', '__cxa_atexit', 'abort_', 'pthread_mutex_lock', 'pthread_mutex_unlock'):
            r = 0
        elif name == 'un': r = 1
        elif name in ('log', 'exp', 'log2', 'sqrt', 'pow'):
            lire = lambda r: struct.unpack('<d', struct.pack('<Q', u.reg_read(r)))[0]
            x = lire(UC_ARM64_REG_D0)
            if name == 'log': x = math.log(x) if x > 0 else float('-inf')
            elif name == 'pow': x = math.pow(x, lire(UC_ARM64_REG_D1))
            else: x = getattr(math, name)(x)
            u.reg_write(UC_ARM64_REG_D0, struct.unpack('<Q', struct.pack('<d', x))[0])
            u.reg_write(UC_ARM64_REG_PC, u.reg_read(UC_ARM64_REG_LR)); return
        elif name == 'frexpf':
            f, x = math.frexp(struct.unpack('<f', struct.pack('<I', u.reg_read(UC_ARM64_REG_S0) & 0xffffffff))[0])
            u.mem_write(u.reg_read(UC_ARM64_REG_X0), struct.pack('<i', x))
            u.reg_write(UC_ARM64_REG_S0, struct.unpack('<I', struct.pack('<f', f))[0])
            u.reg_write(UC_ARM64_REG_PC, u.reg_read(UC_ARM64_REG_LR)); return
        elif name == 'frexp':
            f, x = math.frexp(struct.unpack('<d', struct.pack('<Q', u.reg_read(UC_ARM64_REG_D0)))[0])
            u.mem_write(u.reg_read(UC_ARM64_REG_X0), struct.pack('<i', x))
            u.reg_write(UC_ARM64_REG_D0, struct.unpack('<Q', struct.pack('<d', f))[0])
            u.reg_write(UC_ARM64_REG_PC, u.reg_read(UC_ARM64_REG_LR)); return
        else:
            return super()._hook(u, addr, size, _)
        u.reg_write(UC_ARM64_REG_X0, r)
        u.reg_write(UC_ARM64_REG_PC, u.reg_read(UC_ARM64_REG_LR))


def instances(t, nom):
    for nid in t.order:
        n = t.nodes[nid]
        if n[0] == nom: yield n[1][2], nid


def calculer(m, lib, t, a, region=None):
    M = MODULES[m]
    nid = [n for i, n in instances(t, M['noeud']) if i == a.instance]
    if not nid: sys.exit(f'instance {a.instance} absente')
    noeud = t.raw(nid[0]); racine, = struct.unpack_from('<I', noeud, len(noeud) - 4)
    rgn = region or t.interp(racine, [1.0, a.zoom, 1.0, a.gain] if a.ordre is None else a.ordre)
    if len(rgn) != M['mots']: sys.exit(f'région de {len(rgn)} mots')
    mots = struct.unpack(f'<{len(noeud) // 4}I', noeud)

    e = Emu(lib, verbose=a.verbose); w, h = (int(v) for v in a.taille.split('x'))
    chroma = bytearray(0x200)                         # chromatix_*Type en mémoire
    struct.pack_into('<2I', chroma, 8, mots[0], mots[1])	# enable_section
    chroma[0x78:0x78 + len(noeud) - 72 - 8] = noeud[72:-8]	# reserve
    objet = e.alloc(0x2000); e.call(B + M['objet'], objet)
    p_chroma, p_rgn = e.put(chroma), e.put(struct.pack(f'<{len(rgn)}f', *rgn))
    inp = bytearray(0x200)
    struct.pack_into('<2Q', inp, 0, objet, p_chroma)
    struct.pack_into('<Q', inp, M['region'], p_rgn)
    if m == 'asf':
        s = struct.unpack_from('<12I', chroma, 0x78)
        for off, v in ((0x34, s[5]), (0x36, s[6]), (0x38, s[7]), (0x42, s[8]), (0x3a, s[9]), (0x3c, s[10]), (0x40, s[11])):
            struct.pack_into('<H', inp, off, v)
        struct.pack_into('<2I', inp, 0x44, w, h)		# taille, pour les réglages radiaux
        inp[0x61:0x69] = b'\1' * 8
        struct.pack_into('<Q', inp, 0x50, e.alloc(0x1000))	# visages : aucun
        struct.pack_into('<f', inp, 0x78, a.nettete)
    else:
        struct.pack_into('<2I', inp, 0x1c, w, h)
        struct.pack_into('<Q', inp, 0x30, e.alloc(0x1000))	# visages : aucun
    p_in = e.put(inp)
    p_tab, p_cfg = e.alloc(M['tables'] + 64), e.alloc(256)
    if m == 'asf': p_out = e.put(struct.pack('<2Q', p_tab, p_cfg) + bytes(256))
    else: p_out = e.put(struct.pack('<7Q', p_cfg, *(p_tab + o for o in (0, 0x84, 0xc8, 0x10c, 0x150, 0x194))) + bytes(256))
    e.u.mem_write(B + FONCTIONS + M['f_interp'], struct.pack('<2Q', e.stub('un'), B + M['hw']))
    if a.verbose:
        e.u.hook_add(UC_HOOK_MEM_READ, lambda u, k, ad, n, v, _: print(f'  lu entrée+{ad - p_in:#x} ({n}) par {u.reg_read(UC_ARM64_REG_PC) - B:#x} = {bytes(u.mem_read(ad, n)).hex()}'), begin=p_in, end=p_in + 0x1ff)
    vide = e.put(bytes(64))
    r = e.call(B + M['calcul'], p_in, p_out, vide, vide)
    if r & 0xffffffff: sys.exit(f'calcul : erreur {r:#x} ; {e.log[-3:]}')
    # ISPInputData : tampons de commandes factices
    isp = e.alloc(0x40000); cmd = e.alloc(0x200)
    e.u.mem_write(isp + 0x1018, struct.pack('<Q', cmd))
    for o in range(0, 0x200, 8): e.u.mem_write(cmd + o, struct.pack('<Q', e.alloc(64)))
    e.call(B + M['commandes'], objet, isp, e.put(struct.pack('<Q', p_tab)))
    tab = bytes(e.u.mem_read(p_tab, M['tables']))
    dmi = [(reg, k, tab[o:o + n]) for reg, k, o, n in e.dmi]
    return e.regs, dmi, bytes(e.u.mem_read(p_cfg, 0x48)), rgn


# type des entrées du pilote : IQ (octet de IpeIQSettings), registres, tables ; + 0x100 après LTM
IQ, REGS, APRES = 0xffff, 72, 0x100
SORTIE = {'asf': (3312, 20 | APRES, REGS | APRES), 'hnr': (3360, 22, REGS)}

def entrees(m, regs, dmi, cfg):
    iq, prog, reg = SORTIE[m]
    cfg = bytearray(cfg[:48]); cfg[:4] = struct.pack('<I', 1)	# EN
    L = [(IQ, iq, bytes(cfg))] + [(reg, a, struct.pack(f'<{len(v)}I', *v)) for a, v in regs]
    L += [(prog, k << 24 | a, b) for a, k, b in dmi]
    return b''.join(struct.pack('<3I', t, a, len(b)) + b for t, a, b in L)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('module', choices=[*MODULES, 'tout']); ap.add_argument('lib'); ap.add_argument('tuned')
    ap.add_argument('--liste', action='store_true'); ap.add_argument('--instance', type=int, default=4)
    ap.add_argument('--gain', type=float, default=1.0); ap.add_argument('--zoom', type=float, default=1.0); ap.add_argument('--taille', default='4096x3072')
    ap.add_argument('--ordre', type=lambda s: [float(v) for v in s.split(',')], help='les quatre déclencheurs : compression dynamique, zoom, HDR, gain')
    ap.add_argument('--nettete', type=float, default=1.0, help='force demandée (réglage de netteté d\'Android)')
    ap.add_argument('-o', '--output'); ap.add_argument('--sans', default='', choices=['', *MODULES])
    ap.add_argument('-v', '--verbose', action='store_true')
    a = ap.parse_args()
    t = cc13.Tuned(a.tuned)
    if a.liste:
        G = collections.OrderedDict()
        for i, nid in instances(t, MODULES[a.module]['noeud']):
            b = t.raw(nid); r, = struct.unpack_from('<I', b, len(b) - 4)
            L = list(t.leaves(r)); G.setdefault(repr(L), [L, []])[1].append(i)
        for L, inst in G.values():
            print(len(L), 'régions', sorted({p[1] for p, _ in L})[:12], sorted({p[2] for p, _ in L})[:12], 'instances', inst[:14], len(inst))
        return
    if a.output:
        b = b''.join(entrees(m, *calculer(m, a.lib, t, a)[:3]) for m in ('hnr', 'asf')
                     if a.module in ('tout', m) and a.sans != m)
        open(a.output, 'wb').write(b)
        print(f'{len(b)} octets dans {a.output}'); return
    regs, dmi, cfg, _ = calculer(a.module, a.lib, t, a)
    for r, v in regs: print(f'{r:#x}:', ' '.join(f'{x:08x}' for x in v))
    for r, k, b in dmi: print(f'DMI {r:#x} table {k} ({len(b)} octets):', ' '.join(f'{x:x}' for x in struct.unpack_from(f'<{min(len(b) // 4, 24)}I', b)))
    print('module cfg', struct.unpack('<18I', cfg))

if __name__ == '__main__': main()
