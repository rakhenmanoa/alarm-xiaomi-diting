# U-Boot sur le Xiaomi 12T Pro (diting) — expérimental

But : démarrer comme sur un PC. ABL (signé, irremplaçable) lance U-Boot depuis
`boot_a`, U-Boot affiche un menu puis charge un noyau rangé dans un fichier.

```
ABL → U-Boot (boot_a) → menu → noyau dans /boot → Arch
```

## État

| Étape | Contenu | État |
|---|---|---|
| 1 | Menu à l'écran, boutons, **sans aucun accès au stockage** | menu vu dans QEMU avec le vrai device tree ; **2 essais sur le téléphone : écran noir** (dalle en mode commande : l'écran peut rester noir même si U-Boot tourne) ; 3e image avec journal en mémoire |
| 2 | USB (console, puis stockage présenté au PC) | à faire (répéteur PTN3222 : pas de pilote dans U-Boot) |
| 3 | Lecture de l'UFS | à faire (PHY SM8475, tensions CX et MX : voir le patch noyau 0937) |
| 4 | Démarrer un noyau depuis `/boot` | à faire |

## Contenu

- `construire.sh` : télécharge U-Boot (commit figé), applique `patches/`, produit `out/boot-uboot.img`. Ne flashe rien, et s'arrête si un accès au stockage est activé.
- `patches/0001` : horloges et broches du SM8450/SM8475, d'après les pilotes Linux.
- `patches/0002` : trace à l'écran dès la première instruction (`DITING_FBTRACE`) et zones `no-map` interdites d'accès.
- `diting.config`, `diting.env` : options et menu de l'étape 1.

Le device tree n'est pas dans l'image : ABL transmet celui de `vendor_boot`, le même que pour Linux.

## Essayer

Sans flasher, depuis fastboot :

```sh
fastboot boot out/boot-uboot.img
```

L'image écrit son journal dans la zone ramoops et redémarre seule : 30 s après le
menu sans appui, ou 5 s après une erreur. Sous Linux ensuite :

```sh
sudo cat /sys/fs/pstore/console-ramoops*
```

Si rien ne se passe au bout d'une minute, power maintenu (le journal est alors
souvent perdu). `fastboot boot` peut toucher aux indicateurs du slot dans la GPT
(ABL efface « unbootable ») : vérifier ensuite `diting-boot-successful`.

Boutons : volume haut/bas pour se déplacer, power pour valider (à confirmer).
Pour sortir : « Redemarrer » dans le menu, ou power maintenu.

Limite de l'essai QEMU : il vérifie le démarrage, l'affichage et le menu, pas
les pilotes du SM8475 (horloges, broches, boutons du PMIC).
