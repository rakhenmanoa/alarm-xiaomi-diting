# U-Boot sur le Xiaomi 12T Pro (diting) — expérimental

But : démarrer comme sur un PC. ABL (signé, irremplaçable) lance U-Boot depuis
`boot_a`, U-Boot affiche un menu puis charge un noyau rangé dans un fichier.

```
ABL → U-Boot (boot_a) → menu → noyau dans /boot → Arch
```

## État

| Étape | Contenu | État |
|---|---|---|
| 1 | Menu à l'écran et boutons | ✅ essayé sur le téléphone le 23 déc. 2026 ; journal en mémoire **perdu au redémarrage** (`pstore` vide), lire à l'écran |
| 2 | Lire l'UFS, **sans écriture possible** | ⏳ 1er essai le 24 déc. 2026 : le contrôleur répond, puis délai dépassé (-110) au réveil du PHY ; corrigé en simulation, à réessayer |
| 3 | Démarrer le noyau de `/boot` | ⏳ simulé, pas encore essayé sur le téléphone |
| 4 | USB (console, puis stockage présenté au PC) | à faire (répéteur PTN3222 : pas de pilote dans U-Boot) |

## Contenu

- `construire.sh` : télécharge U-Boot (commit figé), applique `patches/`, produit `out/boot-uboot.img`. Ne flashe rien, et s'arrête si une option capable d'écrire sur le stockage est activée.
- `patches/0001` : horloges et broches du SM8450/SM8475, d'après les pilotes Linux.
- `patches/0002` : trace à l'écran et en mémoire (`DITING_FBTRACE`), essais par étape (`DITING_STOP_AT`), redémarrage à chaud, zones `no-map` interdites d'accès.
- `patches/0003` : bouton volume haut (GPIO 6 du PM8350, que U-Boot ne connaissait pas).
- `patches/0004` : le menu boucle, du dernier choix au premier et inversement.
- `patches/0005` : UFS du SM8475 (réglages du PHY et horloges d'après Linux), lecture seule, vitesse limitée.
- `patches/0006` : commande `reboot_mode bootloader`, pour repasser en fastboot depuis le menu.
- `diting.config`, `diting.env` : options et menu.

Le device tree n'est pas dans l'image : ABL transmet celui de `vendor_boot`, le même que pour Linux.

## Lecture du stockage

Rien n'est lu avant un choix dans le menu.

| Choix | Effet |
|---|---|
| Voir le stockage | démarre l'UFS, affiche la puce et ses unités, puis le contenu de `/boot` |
| Demarrer Linux depuis le stockage | charge `/boot/vmlinuz-linux-diting` et `/boot/initramfs-linux-diting.img` de la partition `userdata`, puis les lance |

Le device tree et la ligne de commande restent ceux de `vendor_boot`, transmis par ABL. Pour vérifier sous
Linux qu'on est passé par U-Boot : `cat /proc/device-tree/chosen/u-boot,version`.

**Lecture seule** (`CONFIG_UFS_READ_ONLY`). Le verrou est dans le pilote UFS, au seul endroit par où passent
les commandes. Seules sont acceptées : INQUIRY, TEST UNIT READY, REQUEST SENSE, READ CAPACITY, READ(10), la
lecture des descripteurs, attributs et indicateurs, et `fDeviceInit` (démarrage de la puce, non conservé).
Tout le reste est refusé avant l'envoi. `SCSI_READ16` n'est pas dans la liste : U-Boot lui donne le code
0x48, qui est SANITIZE (effacement complet) dans la norme.

**Prudence** : 150 MHz et HS-G1 au lieu de 300 MHz et HS-G4 ; aucune requête RPMh, donc les alimentations
restent celles votées par ABL (les perdre coupe l'UFS, voir `docs/pieges.md`).

Limites : le système de fichiers est lu sans rejouer son journal. Après un plantage, un fichier de `/boot`
tout juste écrit peut manquer ; démarrer alors normalement.

Essais du 24 déc. 2026 en simulation :

- UFS de QEMU, secteurs de 4096 octets, `userdata` en partition 37, ext4 avec `metadata_csum_seed` et
  `orphan_file` : partitions et fichiers lus, un vrai noyau arm64 démarré depuis `/boot` par le menu ;
- écriture, effacement et `ext4write` demandés exprès : refusés, image du disque identique ensuite ;
- pilote Qualcomm avec le device tree du téléphone et des registres simulés : horloges et PHY reçoivent les
  valeurs de Linux. La liaison avec une vraie puce, elle, ne se simule pas.

Premier essai sur le téléphone, le 24 déc. 2026 : arrêt avec -110 après `reset`. Trois écarts avec le pilote de
Xiaomi ont été corrigés ensemble (on ne sait pas encore lequel compte) : le PHY est maintenant arrêté et remis à
zéro avant d'être réglé, la table de réglages est complète même à basse vitesse, et le PHY est préparé
avant la remise à zéro du contrôleur. Si le PHY ne démarre toujours pas, l'écran affiche ses registres, les horloges et l'état des
régulateurs du PM8350.

## Passer en fastboot

Depuis le menu de U-Boot : « Redemarrer en fastboot » (pas encore essayé sur le téléphone). U-Boot écrit la demande dans le PMIC, au même endroit que Linux,
sans toucher au stockage. Depuis Linux :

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
