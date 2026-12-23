# U-Boot sur le Xiaomi 12T Pro (diting) — expérimental

But : démarrer comme sur un PC. ABL (signé, irremplaçable) lance U-Boot depuis
`boot_a`, U-Boot affiche un menu puis charge un noyau rangé dans un fichier.

```
ABL → U-Boot (boot_a) → menu → noyau dans /boot → Arch
```

## État

| Étape | Contenu | État |
|---|---|---|
| 1 | Menu à l'écran, boutons, **sans aucun accès au stockage** | ✅ menu et boutons (volume haut et bas, power) essayés sur le téléphone le 23 déc. 2026 ; journal en mémoire **perdu au redémarrage** (`pstore` vide), lire à l'écran |
| 2 | USB (console, puis stockage présenté au PC) | à faire (répéteur PTN3222 : pas de pilote dans U-Boot) |
| 3 | Lecture de l'UFS | à faire (PHY SM8475, tensions CX et MX : voir le patch noyau 0937) |
| 4 | Démarrer un noyau depuis `/boot` | à faire |

## Contenu

- `construire.sh` : télécharge U-Boot (commit figé), applique `patches/`, produit `out/boot-uboot.img`. Ne flashe rien, et s'arrête si un accès au stockage est activé.
- `patches/0001` : horloges et broches du SM8450/SM8475, d'après les pilotes Linux.
- `patches/0002` : trace à l'écran et en mémoire (`DITING_FBTRACE`), essais par étape (`DITING_STOP_AT`), redémarrage à chaud, zones `no-map` interdites d'accès.
- `patches/0003` : bouton volume haut (GPIO 6 du PM8350, que U-Boot ne connaissait pas).
- `patches/0004` : le menu boucle, du dernier choix au premier et inversement.
- `diting.config`, `diting.env` : options et menu de l'étape 1.

Le device tree n'est pas dans l'image : ABL transmet celui de `vendor_boot`, le même que pour Linux.

## Passer en fastboot depuis Linux

```sh
sudo systemctl reboot --reboot-argument=bootloader
```

Le noyau connaît les modes `bootloader` et `recovery` (`/sys/class/reboot-mode/`). Ne pas utiliser
`recovery`, qui n'est pas préparé pour cette installation.

## Jusqu'où va U-Boot ? (essais sans écran ni journal)

`construire.sh N` produit `out/boot-uboot-essaiN.img`, qui redémarre le téléphone dès que l'étape N est
atteinte. Retour immédiat au logo : étape atteinte. Écran noir puis redémarrage au bout d'environ 2 min :
U-Boot s'est bloqué avant.

| Essai | Étape atteinte |
|---|---|
| 1 | première instruction : ABL lance bien U-Boot |
| 2 | device tree d'ABL et mémoire lus |
| 3 | tables de pages et caches actifs |
| 4 | tout est initialisé, juste avant le menu |

Résultat du 23 déc. 2026 sur le diting : les quatre étapes sont atteintes et l'image complète affiche ses
premières lignes à l'écran. Avant cela, écran noir. Deux changements ont été faits en même temps, on ne sait pas lequel était
nécessaire :

- l'en-tête de l'image a un décalage de chargement de 0, comme Linux (il valait −2 Gio par défaut) ;
- les essais redémarrent par PSCI SYSTEM_RESET, et non plus « à chaud ».

Témoin à faire d'abord : `fastboot boot` avec l'image `boot` de Linux qui marche. Si Linux ne démarre pas
ainsi, c'est `fastboot boot` qui ne convient pas, pas U-Boot.

## Rafraîchissement de la dalle

La dalle est en mode commande : elle garde sa dernière image tant que le moteur d'affichage n'en envoie pas une
autre. `ECRAN=N construire.sh` choisit la méthode : `0` ne touche à rien (réglages d'ABL), `1` rafraîchissement
automatique (l'image se fige sur le téléphone), `2` une image envoyée après chaque mise à jour (par défaut,
le menu s'affiche).

## Essayer l'image complète

Sans flasher, depuis fastboot :

```sh
fastboot boot out/boot-uboot.img
```

L'image écrit son journal dans la zone ramoops et redémarre seule : 30 s après le menu sans appui, ou 5 s
après une erreur. Elle demande un redémarrage « à chaud » (PSCI SYSTEM_RESET2), car un redémarrage ordinaire
laisse `pstore` vide. Sous Linux ensuite :

```sh
sudo sh -c 'cat /sys/fs/pstore/console-ramoops* /var/lib/systemd/pstore/*/console-ramoops*'
```

Essayé le 23 déc. 2026 : `pstore` reste vide. Soit le redémarrage « à chaud » n'est pas accepté, soit le
chargeur efface la mémoire. Le journal n'est donc pas utilisable, sauf si U-Boot lance Linux sans redémarrer.

Si rien ne se passe après 3 minutes, power maintenu. `fastboot boot` n'écrit pas l'image, mais ABL peut
toucher aux indicateurs du slot dans la GPT : vérifier ensuite `diting-boot-successful`.

Boutons : volume haut/bas pour se déplacer (le menu boucle), power pour valider. Éviter « Exit » : il mène à
une ligne de commande, inutilisable sans clavier.
Pour sortir : « Redemarrer » dans le menu, ou power maintenu.

Limite de l'essai QEMU : il vérifie le démarrage, l'affichage et le menu, pas
les pilotes du SM8475 (horloges, broches, boutons du PMIC).
