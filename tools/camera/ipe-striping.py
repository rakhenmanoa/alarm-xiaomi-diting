#!/usr/bin/env python3
"""Calcule le découpage en bandes de l'IPE avec la bibliothèque de CamX (libipebpsstriping.so),
exécutée dans l'émulateur de bps-striping.py. La bibliothèque n'est pas dans le dépôt.

Usage : ipe-striping.py LIB.so LARGEUR HAUTEUR [--sortie LxH] [--zoom G,H,L,H] [-o sortie.bin]
                        [--format 20] [--iq off,val,...] [--topologie 0] [--iq-out iq.bin] [-v]
Une passe (pleine résolution, sans images réduites) : entrée IPE_INPUT_IMAGE_FULL (0),
sortie IPE_OUTPUT_IMAGE_DISPLAY (8). La fenêtre de zoom est obligatoire : sans elle la
bibliothèque rend 0xa0001. --iq-out écrit l'IpeIQSettings (6180 octets) qui va avec le découpage.

Format produit : en-tête de 11400 octets (passes de 1324 octets depuis l'octet 64), bandes de
2120 octets, comme dans le DWARF de CAMERA_ICP_480.elf et le code du firmware chargé (.mbn).
Dépendances : pip install unicorn pyelftools"""
import argparse, importlib.util, os, struct, sys

ICI = os.path.dirname(os.path.abspath(__file__))
_s = importlib.util.spec_from_file_location('bps_striping', os.path.join(ICI, 'bps-striping.py'))
bps = importlib.util.module_from_spec(_s)
_s.loader.exec_module(bps)

CFG_SIZE, IQ_SIZE = 8336, 6180		# IpeConfigIoData, IpeIQSettings
IN_FULL, OUT_DISPLAY = 0, 8		# IPE_IO_IMAGES
HDR, PASS0, PASS_SIZE, STRIPE = 11400, 64, 1324, 2120
PASS_LINES, PASS_NSTRIPES, PASS_OFFSET = 496, 1316, 1320
PAIR_DISPLAY = 18			# paire (première, dernière) de la sortie DISPLAY
ICA1, ICA2 = 0, 588

def taille(t):
    w, h = t.lower().split('x')
    return int(w), int(h)

def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('lib'); ap.add_argument('width', type=int); ap.add_argument('height', type=int)
    ap.add_argument('--sortie', type=taille, help='taille de sortie (défaut : celle de l\'entrée)')
    ap.add_argument('--zoom', help='gauche,haut,largeur,hauteur dans l\'entrée (défaut : tout)')
    ap.add_argument('-o', '--output', default='ipe-sl.bin')
    ap.add_argument('--iq-out', help='écrire aussi l\'IpeIQSettings')
    ap.add_argument('--params', metavar='DOSSIER',
                    help='écrire dans ce dossier ipe-params-LxH-LxH.bin, lu par le nœud V4L2 de l\'IPE')
    ap.add_argument('--reglage', help='entrées de camx-ipe.py -o, jointes au fichier du pilote ; leurs '
                    'interrupteurs comptent dans le découpage')
    ap.add_argument('--iq', default='', help='paires octet,valeur dans IpeIQSettings')
    ap.add_argument('--format', type=int, default=20, help='20 LINEAR_NV12')
    ap.add_argument('--topologie', type=int, default=0, help='IpeTopologyType')
    ap.add_argument('--titan', type=lambda v: int(v, 0), default=0x60800)
    ap.add_argument('--hw', type=lambda v: int(v, 0), default=0x20000000)
    ap.add_argument('-v', '--verbose', action='store_true')
    a = ap.parse_args()
    w, h = a.width, a.height
    ow, oh = a.sortie or (w, h)
    zx, zy, zw, zh = [int(v) for v in a.zoom.split(',')] if a.zoom else (0, 0, w, h)

    cfg = bytearray(CFG_SIZE)
    bps.image(cfg, IN_FULL, a.format, w, h)
    bps.image(cfg, OUT_DISPLAY, a.format, ow, oh)
    # icaMaxUpscalingQ16, maxBatchSize, muxMode, topologyType
    struct.pack_into('<4I', cfg, 5964, 0x10000, 1, 0, a.topologie)

    fenetre = struct.pack('<2I2i2I', w, h, zx, zy, zw, zh)	# IpeZoomWindow
    iq = bytearray(IQ_SIZE)
    for base in (ICA1, ICA2):		# zoomWindow, ifeZoomWindow
        struct.pack_into('<2I2i2I', iq, base, w, h, 0, 0, w, h)
        struct.pack_into('<2I2i2I', iq, base + 24, w, h, 0, 0, w, h)
        struct.pack_into('<I', iq, base + 48, 1)	# interpolation bilinéaire : pas de table à fournir
    iq[ICA1:ICA1 + 24] = fenetre
    for base in (3584, 3600, 5340):	# bornes vidéo, affichage, appli : 0 par défaut, image noire ;
        # valeur sur 8 bits : avec 1023 et la netteté, l'arrondi donne 256, donc un point noir
        struct.pack_into('<4I', iq, base, 0, 255, 0, 255)
    reglage = open(a.reglage, 'rb').read() if a.reglage else b''
    o = 0
    while o < len(reglage):			# type, adresse, octets, données
        t, adr, n = struct.unpack_from('<3I', reglage, o)
        if t == 0xffff:
            iq[adr:adr + n] = reglage[o + 12:o + 12 + n]
        o += 12 + n
    p = [int(v, 0) for v in a.iq.split(',') if v]
    for i in range(0, len(p) - 1, 2):
        struct.pack_into('<I', iq, p[i], p[i + 1])
    if a.iq_out:
        open(a.iq_out, 'wb').write(iq)

    e = bps.Emu(a.lib, verbose=a.verbose)
    pcfg, piq, pz = e.put(cfg), e.put(iq), e.put(fenetre)
    memop = e.put(struct.pack('<QQ', e.stub('sl_alloc'), e.stub('sl_free')))
    ph, pbuf, pscratch = e.put(bytes(8)), e.put(bytes(4)), e.put(bytes(64))
    rc = e.call('IPEStripingLibraryContextCreate', pcfg, memop, a.titan, a.hw, ph, pbuf, pscratch)
    if rc:
        sys.exit(f'ContextCreate : erreur {rc:#x}')
    handle, = struct.unpack('<Q', e.u.mem_read(ph, 8))
    size, = struct.unpack('<I', e.u.mem_read(pbuf, 4))
    # IPEStripingLibExecuteParams, sans remplissage : iq, ica1, ica2, zoom, prevZoom,
    # maxNumOfCoresToUse, reConfigIo, trois passes supplémentaires vides
    exe = e.put(struct.pack('<5QIQ', piq, piq + ICA1, piq + ICA2, pz, pz, 1, 0) + bytes(3 * 44))
    out, meta = e.alloc(size), e.alloc(4096)
    user = e.put(struct.pack('<8IQ2I', 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0))	# userIPEArgs
    rc = e.call('IPEStripingLibraryExecute', handle, exe, out, meta, user)
    if rc:
        sys.exit(f'Execute : erreur {rc:#x}')
    sl = bytes(e.u.mem_read(out, size))

    n, = struct.unpack_from('<H', sl, 50)
    passes, = struct.unpack_from('<I', sl, 60)
    if not n or passes != 1 or struct.unpack_from('<H', sl, PASS0 + PASS_NSTRIPES)[0] != n \
       or struct.unpack_from('<I', sl, PASS0 + PASS_OFFSET)[0] != HDR - PASS0:
        sys.exit(f'découpage inattendu : {passes} passe(s), {n} bande(s)')
    open(a.output, 'wb').write(sl)
    li = struct.unpack_from('<70H', sl, PASS0 + PASS_LINES)
    print(f'{w}x{h} -> {ow}x{oh} : {n} bande(s), lignes entrée {li[0]}-{li[1]}, '
          f'sortie {li[2 * PAIR_DISPLAY]}-{li[2 * PAIR_DISPLAY + 1]}, {size} octets dans {a.output}')
    pos = 0
    for i in sorted(range(n), key=lambda k: struct.unpack_from('<H', sl, HDR + k * STRIPE + 72)[0]):
        px = struct.unpack_from('<70H', sl, HDR + i * STRIPE)
        s0, s1 = px[2 * PAIR_DISPLAY], px[2 * PAIR_DISPLAY + 1]
        print(f'  bande {i} : entrée {px[0]}-{px[1]}, sortie {s0}-{s1}'
              + ('' if s0 == pos else '  <- trou ou recouvrement'))
        pos = s1 + 1
    if pos != ow:
        sys.exit(f'les bandes couvrent {pos} pixels sur {ow}')
    if a.params:	# en-tête « IPEP » de camss-ipe.c, puis IpeIQSettings et découpage
        nom = os.path.join(a.params, f'ipe-params-{w}x{h}-{ow}x{oh}.bin')
        debut_sl = 48 + IQ_SIZE + (-IQ_SIZE % 8)
        blob = struct.pack('<4s11I', b'IPEP', 2, w, h, ow, oh, 48, IQ_SIZE, debut_sl, len(sl),
                           debut_sl + len(sl), len(reglage)) + iq
        open(nom, 'wb').write(blob.ljust(debut_sl, b'\0') + sl + reglage)
        print(f'paramètres du pilote dans {nom}')

if __name__ == '__main__':
    main()
