#!/usr/bin/env python3
"""Décalage de phase (PDAF) d'images du flux de phase du S5KHP1.

Le HP1 en 4096 x 3072 envoie sur le canal virtuel 1 une image de 1360 x 1528 en RAW10
(lignes de 1712 octets en mémoire) : chaque ligne y est répétée deux fois (764 lignes
utiles) et les colonnes alternent les deux vues, gauche et droite. Dans une zone floue les
deux vues sont décalées horizontalement ; le décalage change de signe de part et d'autre
de la mise au point.

  pd-disparite.py IMAGE.raw [IMAGE.raw…] [--image N] [--grille 3]

Pour chaque fichier (plusieurs images à la suite possibles, --image choisit laquelle,
dernière par défaut) : décalage de la vue droite par rapport à la gauche, en pixels de la
vue (sous-pixel, par minimum de la somme des écarts absolus et parabole), au centre puis
sur une grille ; « confiance » = contraste de la zone (petit : mesure peu fiable).
Le noir (64) est retiré et les deux vues sont égalisées colonne par colonne avant la mesure.
"""
import sys

import numpy as np

W, H, STRIDE, NOIR = 1360, 1528, 1712, 64.0
TAILLE = STRIDE * H


def deballer(b):
    a = np.frombuffer(b, np.uint8).reshape(H, STRIDE)[:, :W * 5 // 4]
    a = a.reshape(H, -1, 5).astype(np.uint16)
    out = np.empty((H, a.shape[1] * 4), np.uint16)
    for i in range(4):
        out[:, i::4] = (a[:, :, i] << 2) | ((a[:, :, 4] >> (2 * i)) & 3)
    return out


def vues(img):
    u = img[0::2].astype(np.float64) - NOIR          # lignes uniques
    g, d = u[:, 0::2], u[:, 1::2]
    # égalisation : rapport des moyennes par colonne, lissé
    mg, md = g.mean(0), d.mean(0)
    k = np.convolve(np.where(md > 1, mg / np.maximum(md, 1e-3), 1.0), np.ones(31) / 31, 'same')
    return g, d * k


def decalage(g, d, maxs=16):
    """Décalage s tel que d(x) ≈ g(x + s), sous-pixel ; contraste de la zone."""
    h, w = g.shape
    if w <= 2 * maxs + 8:
        return float('nan'), 0.0
    m = slice(maxs, w - maxs)
    ref = g[:, m]
    sad = []
    for s in range(-maxs, maxs + 1):
        sad.append(np.abs(ref - d[:, maxs - s:w - maxs - s]).mean())
    sad = np.array(sad)
    i = int(sad.argmin())
    s = float(i - maxs)
    if 0 < i < len(sad) - 1:
        a, b, c = sad[i - 1], sad[i], sad[i + 1]
        den = a - 2 * b + c
        if den > 0:
            s += 0.5 * (a - c) / den
    contraste = float(np.abs(np.diff(ref, axis=1)).mean())
    return s, contraste


def main():
    args = [a for a in sys.argv[1:]]
    num, grille = -1, 3
    if '--image' in args:
        k = args.index('--image'); num = int(args[k + 1]); del args[k:k + 2]
    if '--grille' in args:
        k = args.index('--grille'); grille = int(args[k + 1]); del args[k:k + 2]
    if not args:
        sys.exit(__doc__)
    for f in args:
        b = open(f, 'rb').read()
        n = len(b) // TAILLE
        if not n:
            print(f'{f} : moins d\'une image ({len(b)} octets)')
            continue
        i = num if num >= 0 else n - 1
        img = deballer(b[i * TAILLE:(i + 1) * TAILLE])
        g, d = vues(img)
        h, w = g.shape
        # zone utile : lignes non noires
        actives = np.where(g.mean(1) > 1.0)[0]
        r0, r1 = (actives.min(), actives.max() + 1) if len(actives) else (0, h)
        hh = r1 - r0
        c = decalage(g[r0 + hh // 3:r0 + 2 * hh // 3, w // 3:2 * w // 3],
                     d[r0 + hh // 3:r0 + 2 * hh // 3, w // 3:2 * w // 3])
        print(f'{f} : image {i + 1}/{n}, lignes utiles {r0}-{r1}, '
              f'centre {c[0]:+.2f} px (confiance {c[1]:.1f})')
        for gy in range(grille):
            ligne = []
            for gx in range(grille):
                ys = slice(r0 + gy * hh // grille, r0 + (gy + 1) * hh // grille)
                xs = slice(gx * w // grille, (gx + 1) * w // grille)
                s, k = decalage(g[ys, xs], d[ys, xs])
                ligne.append(f'{s:+6.2f} ({k:4.1f})')
            print('   ', '  '.join(ligne))


if __name__ == '__main__':
    main()
