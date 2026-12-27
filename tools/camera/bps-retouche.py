#!/usr/bin/env python3
"""Retouche un bloc de réglage du BPS (bps-params-*.bin) sans le recalculer : noir, courbe de tons,
saturation. Le découpage et les autres modules ne changent pas.

Usage : bps-retouche.py ENTREE SORTIE [--noir 64] [--gamma TABLE.bin] [--saturation S]
  --noir N        noir du capteur sur 10 bits, retiré par le BLS (échelle 18 bits : N x 256)
  --gamma TABLE   table de bps-gamma.py (remplace celle du bloc)
  --saturation S  coefficients de chrominance BT.601 x S (1,2 pour le HP1)
"""
import argparse
import struct

p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
p.add_argument('entree')
p.add_argument('sortie')
p.add_argument('--noir', type=float)
p.add_argument('--gamma')
p.add_argument('--saturation', type=float)
a = p.parse_args()

d = bytearray(open(a.entree, 'rb').read())
magie, _, w, h, _, _, regs, nregs, glut, nglut = struct.unpack_from('<10I', d)
if magie != 0x50535042:
    raise SystemExit(f'{a.entree} : pas un bloc du BPS')

nouveau = {}
if a.noir is not None:
    n = round(a.noir * 256)
    nouveau[0x3e68] = n << 14 & 0xffffffff
    nouveau[0x3e6c] = int((1 << 18) / ((1 << 18) - n) * 2048)
if a.saturation is not None:
    def c(v):
        return round(v * a.saturation * 1024) & 0x1fff
    nouveau[0x5480] = c(0.498) << 16 | c(-0.330)
    nouveau[0x5484] = c(-0.168)
    nouveau[0x5498] = c(-0.081) << 16 | c(-0.417)
    nouveau[0x549c] = c(0.498)
faits = set()
for o in range(regs, regs + nregs, 8):
    r, = struct.unpack_from('<I', d, o)
    if r in nouveau:
        struct.pack_into('<I', d, o + 4, nouveau[r])
        faits.add(r)
if faits != set(nouveau):
    raise SystemExit('registres absents du bloc : ' + ' '.join(hex(r) for r in set(nouveau) - faits))
if a.gamma:
    t = open(a.gamma, 'rb').read()
    if len(t) != nglut:
        raise SystemExit(f'table gamma de {len(t)} octets, {nglut} attendus')
    d[glut:glut + nglut] = t
open(a.sortie, 'wb').write(d)
print(f'{a.sortie} : {w}x{h}, ' + ', '.join(f'{r:#x}={v:#x}' for r, v in sorted(nouveau.items())))
