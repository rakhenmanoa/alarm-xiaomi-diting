#!/usr/bin/env python3
"""Rapport sur une nouvelle version du noyau : ce qu'une compilation réussie ne montre pas.

  rapport-noyau.py --base <sources de référence> --neuf <sources neuves>
                   --paquet pkgbuilds/linux-diting --amont <patches diting-ubuntu>
                   --sortie rapport.md [--cross aarch64-linux-gnu-]

1. où atterrit chaque morceau de patch (autre fonction qu'avant, contexte présent plusieurs fois) ;
2. ce qui change dans la mémoire réservée du DTB ;
3. ce qui change dans les pilotes dont dépend le diting.

Les deux arbres sont modifiés (patches appliqués) : donner des copies fraîches. Les
pilotes sont comparés avant l'application des patches.
"""
import argparse
import glob
import os
import re
import subprocess
import sys

DTS = "arch/arm64/boot/dts/qcom/sm8475-xiaomi-diting"

PILOTES = {
    "Stockage (UFS)": ["drivers/ufs/core", "drivers/ufs/host/ufs-qcom*",
                       "drivers/phy/qualcomm/phy-qcom-qmp-ufs.c"],
    "Son et DSP": ["drivers/misc/fastrpc.c", "sound/soc/qcom", "drivers/soundwire/qcom.c",
                   "sound/soc/codecs/wcd938x*", "sound/soc/codecs/lpass-*",
                   "sound/soc/codecs/cs35l41*"],
    "Affichage et GPU": ["drivers/gpu/drm/msm/msm_*", "drivers/gpu/drm/msm/dsi",
                         "drivers/gpu/drm/msm/disp/dpu1", "drivers/gpu/drm/msm/adreno/a6xx*",
                         "drivers/gpu/drm/msm/adreno/a7xx*", "drivers/gpu/drm/msm/adreno/adreno_*"],
    "Alimentation, horloges, bus": ["drivers/clk/qcom/*-sm8450.c", "drivers/clk/qcom/clk-*",
                                    "drivers/clk/qcom/gdsc.c", "drivers/pmdomain/qcom/rpmhpd.c",
                                    "drivers/interconnect/qcom/sm8450.*",
                                    "drivers/interconnect/qcom/icc-rpmh*",
                                    "drivers/interconnect/qcom/bcm-voter*",
                                    "drivers/regulator/qcom-rpmh-regulator.c",
                                    "drivers/base/core.c"],
    "Mémoire et firmware": ["arch/arm64/boot/dts/qcom/sm8450.dtsi",
                            "drivers/of/of_reserved_mem.c", "drivers/firmware/qcom"],
    "Modem et Wi-Fi": ["drivers/net/ipa", "drivers/remoteproc/qcom*",
                       "drivers/net/wireless/ath/ath11k"],
    "Caméra et vidéo": ["drivers/media/platform/qcom/camss", "drivers/media/platform/qcom/iris",
                        "drivers/i2c/busses/i2c-qcom-cci.c"],
    "Binder (Waydroid)": ["drivers/android"],
}
# mémoire donnée à un autre processeur, ou réservée : la cause des plantages de la 7.4
SENSIBLE = re.compile(r"qcom_scm_assign_mem|reserved_mem|no-map|reusable|/reserved-memory")


def lire(chemin):
    try:
        with open(chemin, encoding="utf-8", errors="replace") as f:
            return f.read().split("\n")
    except OSError:
        return []


def serie(src):
    v = {}
    for l in lire(os.path.join(src, "Makefile"))[:10]:
        m = re.match(r"(VERSION|PATCHLEVEL|SUBLEVEL)\s*=\s*(\d+)", l)
        if m:
            v[m[1]] = m[2]
    return f"{v['VERSION']}.{v['PATCHLEVEL']}", ".".join(
        x for x in (v["VERSION"], v["PATCHLEVEL"], v.get("SUBLEVEL", "0")))


def liste_patches(src, paquet, amont):
    """Même choix et même ordre que apply-series.sh."""
    ports = os.path.join(paquet, "ports", serie(src)[0])
    if not os.path.isdir(ports):
        cle = lambda d: [int(x) for x in os.path.basename(d).split(".")]
        ports = sorted((d for d in glob.glob(os.path.join(paquet, "ports", "*")) if os.path.isdir(d)),
                       key=cle)[-1]
    skip = {l.strip() for l in lire(os.path.join(ports, "skip"))}
    r = []
    for p in sorted(glob.glob(os.path.join(amont, "*.patch"))) + \
            sorted(glob.glob(os.path.join(paquet, "09*.patch"))):
        n = os.path.basename(p)
        if n in skip:
            continue
        port = os.path.join(ports, n)
        r.append((n, port if os.path.isfile(port) else p))
    fix = os.path.join(ports, "fixups.patch")
    if os.path.isfile(fix):
        r.append(("fixups.patch", fix))
    return r


def morceaux(patch):
    """[(fichier, [(titre, lignes d'avant, nb de lignes de contexte en tête)])]"""
    fichiers, h, reste_a, reste_n = [], None, 0, 0
    lignes = lire(patch)
    for i, l in enumerate(lignes):
        if reste_a > 0 or reste_n > 0:
            c = l[:1]
            if c in (" ", ""):
                h["avant"].append(l[1:])
                if h["tete_ouverte"]:
                    h["tete"] += 1
                reste_a -= 1
                reste_n -= 1
            elif c == "-":
                h["avant"].append(l[1:])
                h["tete_ouverte"] = False
                reste_a -= 1
            elif c == "+":
                h["tete_ouverte"] = False
                reste_n -= 1
            continue
        if l.startswith("+++ ") and i and lignes[i - 1].startswith("--- "):
            f = l[4:].split("\t")[0].strip()
            if f == "/dev/null":
                f = lignes[i - 1][4:].split("\t")[0].strip()
            fichiers.append((f.split("/", 1)[1], []))
            continue
        m = re.match(r"@@ -\d+(?:,(\d+))? \+\d+(?:,(\d+))? @@ ?(.*)", l)
        if m and fichiers:
            reste_a = int(m[1]) if m[1] else 1
            reste_n = int(m[2]) if m[2] else 1
            h = {"titre": m[3].strip(), "avant": [], "tete": 0, "tete_ouverte": True}
            fichiers[-1][1].append(h)
    return fichiers


def titre(lignes, n, fichier):
    """Fonction, tableau ou nœud qui contient la ligne d'indice n."""
    n = min(n, len(lignes) - 1)
    if fichier.endswith((".dts", ".dtsi")):
        def retrait(l):
            return len(l) - len(l.lstrip("\t "))
        ici = retrait(lignes[n]) if lignes[n].strip() else 99
        for k in range(n - 1, -1, -1):
            l = lignes[k]
            if l.rstrip().endswith("{") and retrait(l) < ici:
                return l.strip()
        return ""
    for k in range(n - 1, -1, -1):
        l = lignes[k]
        if re.match(r"[A-Za-z_$]", l) and not re.match(r"\w+:\s*$", l):
            return l.strip()
    return ""


def meme(a, b):
    a, b = " ".join(a.split()), " ".join(b.split())
    n = min(len(a), len(b))
    return a[:n] == b[:n] if n >= 12 else a == b


def appliquer(src, patches):
    """Applique la série ; rend ({(patch, fichier, n): infos}, message d'échec ou None)."""
    lieux = {}
    for nom, chemin in patches:
        parts = morceaux(chemin)
        avant = {f: lire(os.path.join(src, f)) for f, _ in parts}
        r = subprocess.run(["patch", "-d", src, "-Np1", "-F0", "--no-backup-if-mismatch", "--verbose"],
                           stdin=open(chemin, "rb"), capture_output=True, env={**os.environ, "LC_ALL": "C"})
        texte = r.stdout.decode(errors="replace")
        if r.returncode:
            detail = [l for l in texte.split("\n") if "FAILED" in l or "can't find" in l]
            return lieux, f"`{nom}` : {'; '.join(detail[:4]) or texte[-300:]}"
        lignes_h, k = [], -1
        for l in texte.split("\n"):
            if re.match(r"(patching|checking) (file|symbolic)", l):
                k += 1
                lignes_h.append([])
            m = re.match(r"Hunk #\d+ succeeded at (\d+)", l)
            if m and k >= 0:
                lignes_h[k].append(int(m[1]))
        for (f, hs), pos in zip(parts, lignes_h):
            apres = lire(os.path.join(src, f))
            if not avant[f] or not apres:
                continue  # fichier créé ou supprimé
            for i, (h, l) in enumerate(zip(hs, pos)):
                bloc = h["avant"]
                fois = 0
                if len(bloc) >= 2:
                    a = avant[f]
                    fois = sum(1 for x in range(len(a) - len(bloc) + 1)
                               if a[x] == bloc[0] and a[x:x + len(bloc)] == bloc)
                lieux[(nom, f, i + 1)] = {
                    "ligne": l + h["tete"],
                    "lieu": titre(apres, l - 1 + h["tete"], f),
                    "annonce": h["titre"],
                    "debut": titre(apres, l - 1, f),
                    "fois": fois,
                }
    return lieux, None


def memoire(src, cross):
    """Compile le DTB du diting ; rend {nœud: {propriété: valeur}} ou un message d'erreur."""
    make = ["make", "-C", src, "ARCH=arm64"] + ([f"CROSS_COMPILE={cross}"] if cross else [])
    for cible in (["defconfig"], ["-j4", "qcom/sm8475-xiaomi-diting.dtb"]):
        r = subprocess.run(make + cible, stdin=subprocess.DEVNULL, capture_output=True, text=True)
        if r.returncode:
            return None, r.stderr[-500:]
    dts = subprocess.run(["dtc", "-q", "-I", "dtb", "-O", "dts", os.path.join(src, DTS + ".dtb")],
                         capture_output=True, text=True).stdout.split("\n")
    zones, dans, nom = {}, False, None
    for l in dts:
        s = l.strip()
        if l == "\treserved-memory {":
            dans = True
        elif dans and l == "\t};":
            break
        elif dans and s.endswith("{"):
            nom = s[:-1].strip()
            zones[nom] = {}
        elif dans and nom and s.endswith(";") and s != "};":
            p, _, v = s[:-1].partition(" = ")
            if p != "phandle":
                zones[nom][p] = v or "oui"
    return zones, None


def decrire(z):
    ordre = ["reg", "size", "no-map", "reusable", "compatible"]
    return ", ".join(p if z[p] == "oui" else f"{p} {z[p]}" for p in ordre if p in z) or "vide"


def fichiers_de(src, motifs):
    r = set()
    for m in motifs:
        for p in glob.glob(os.path.join(src, m)):
            if os.path.isdir(p):
                for d, _, fs in os.walk(p):
                    r.update(os.path.relpath(os.path.join(d, f), src) for f in fs)
            else:
                r.add(os.path.relpath(p, src))
    return r


def pilotes(base, neuf):
    tableau, alertes = [], []
    for nom, motifs in PILOTES.items():
        change = []
        for f in sorted(fichiers_de(base, motifs) | fichiers_de(neuf, motifs)):
            r = subprocess.run(["diff", "-uN", os.path.join(base, f), os.path.join(neuf, f)],
                               capture_output=True)
            if r.returncode == 0:
                continue
            d = r.stdout.decode(errors="replace").split("\n")[2:]
            plus = [l for l in d if l.startswith("+")]
            moins = [l for l in d if l.startswith("-")]
            change.append((len(plus) + len(moins), f, len(plus), len(moins)))
            touche = [l for l in plus + moins if SENSIBLE.search(l) and len(l.strip()) > 2]
            # une ligne seulement déplacée ou réindentée n'est pas un changement
            net = [l for l in touche
                   if not any(o[0] != l[0] and o[1:].split() == l[1:].split() for o in touche)]
            if net:
                alertes.append((f, net))
        tableau.append((nom, sorted(change, reverse=True)))
    return tableau, alertes


def main():
    ap = argparse.ArgumentParser()
    for o in ("base", "neuf", "paquet", "amont", "sortie"):
        ap.add_argument("--" + o, required=True)
    ap.add_argument("--cross", default="")
    a = ap.parse_args()
    vb, vn = serie(a.base)[1], serie(a.neuf)[1]
    o = [f"# Linux {vn} pour le diting : à vérifier avant d'installer", "",
         f"Comparé à Linux {vb}. Un build réussi ne prouve pas que le noyau marche sur le téléphone.", ""]
    points = 0

    tableau, alertes = pilotes(a.base, a.neuf)
    pb, eb = appliquer(a.base, liste_patches(a.base, a.paquet, a.amont))
    pn, en = appliquer(a.neuf, liste_patches(a.neuf, a.paquet, a.amont))

    o += ["## 1. Correctifs", ""]
    if en:
        points += 1
        o += [f"❌ **La série ne s'applique pas en entier.** Arrêt sur {en}", ""]
    if eb:
        o += [f"Référence incomplète (Linux {vb}) : {eb}", ""]
    bouge = [(c, pb[c], x) for c, x in pn.items() if c in pb and not meme(pb[c]["lieu"], x["lieu"])]
    doute = [(c, x) for c, x in pn.items()
             if x["fois"] > 1 and x["annonce"] and not c[1].endswith((".dts", ".dtsi"))
             and not meme(x["annonce"], x["debut"])]
    if bouge:
        points += len(bouge)
        o += ["⚠️ **Ne sont plus au même endroit** (autre fonction, tableau ou nœud) :", "",
              "| Correctif | Fichier | Avant | Maintenant |", "|---|---|---|---|"]
        o += [f"| `{c[0][:4]}` n° {c[2]} | `{c[1]}` | `{b['lieu'][:70]}` | `{x['lieu'][:70]}` (l. {x['ligne']}) |"
              for c, b, x in bouge]
        o.append("")
    if doute:
        points += len(doute)
        o += ["⚠️ **Emplacement douteux** : le même texte existe plusieurs fois dans le fichier, et le",
              "correctif annonce un autre endroit que celui où il est tombé.", "",
              "| Correctif | Fichier | Annoncé | Tombé dans |", "|---|---|---|---|"]
        o += [f"| `{c[0][:4]}` n° {c[2]} | `{c[1]}` | `{x['annonce'][:70]}` | `{x['debut'][:70]}` (l. {x['ligne']}) |"
              for c, x in doute]
        o.append("")
    if not (en or bouge or doute):
        total = f"{len({c[0] for c in pn})} correctifs, {len(pn)} morceaux"
        if eb:
            points += 1
            o += [f"⚠️ {total} appliqués, mais **emplacements non comparés** : la série ne passe pas sur la référence.", ""]
        else:
            o += [f"✅ {total}, tous au même endroit qu'avant.", ""]

    o += ["## 2. Mémoire réservée", ""]
    mb, xb = memoire(a.base, a.cross) if not eb else (None, "série incomplète")
    mn, xn = memoire(a.neuf, a.cross) if not en else (None, "série incomplète")
    if mn is None:
        points += 1
        o += ["❌ DTB non compilé :", "", "```", xn, "```", ""]
    elif mb is None:
        points += 1
        o += [f"⚠️ Pas de comparaison, DTB de référence non compilé ({xb.strip()[-200:]}).", ""]
    else:
        lignes = []
        for z in sorted(set(mb) | set(mn)):
            if mb.get(z) != mn.get(z):
                lignes.append(f"| `{z}` | {decrire(mb[z]) if z in mb else 'absente'} | "
                              f"{decrire(mn[z]) if z in mn else '**absente**'} |")
        if lignes:
            points += len(lignes)
            o += ["⚠️ **Zones modifiées.** Une zone en moins, ou `reusable`, peut faire planter le téléphone",
                  "(`synchronous external abort`).", "", "| Zone | Avant | Maintenant |", "|---|---|---|"]
            o += lignes + [""]
        else:
            o += [f"✅ {len(mn)} zones, identiques.", ""]

    o += ["## 3. Pilotes dont dépend le téléphone", ""]
    if alertes:
        points += len(alertes)
        o += ["⚠️ **Mémoire réservée ou donnée à un autre processeur** : lire ces changements en premier.", ""]
        for f, net in alertes:
            o += [f"`{f}`", "", "```diff"] + [l[:150] for l in net[:12]]
            if len(net) > 12:
                o.append(f"… {len(net) - 12} autres lignes")
            o += ["```", ""]
    o += ["| Domaine | Fichiers modifiés | Lignes | Les plus changés |", "|---|---|---|---|"]
    for nom, ch in tableau:
        gros = ", ".join(f"`{os.path.basename(f)}` (+{p}/-{m})" for _, f, p, m in ch[:4])
        o.append(f"| {nom} | {len(ch)} | +{sum(c[2] for c in ch)}/-{sum(c[3] for c in ch)} | {gros or '—'} |")
    maj = vn.split(".")
    journal = ".".join(maj[:2]) if maj[2] == "0" else vn
    o += ["", f"[Journal des changements](https://cdn.kernel.org/pub/linux/kernel/v{maj[0]}.x/ChangeLog-{journal})", "",
          "## Sur le téléphone", "",
          "1. Garder sur le PC les images de démarrage qui marchent.",
          "2. Installer, puis suivre « Vérifications » dans `docs/noyau.md`.",
          "3. Remplir la mémoire et lire 16 Go avant toute mise à jour de pacman."]
    o.insert(4, f"**{points} point(s) à regarder.**\n" if points else "**Rien de particulier à signaler.**\n")
    with open(a.sortie, "w", encoding="utf-8") as f:
        f.write("\n".join(o) + "\n")
    print(f"{a.sortie} : {points} point(s) à regarder")


if __name__ == "__main__":
    sys.exit(main())
