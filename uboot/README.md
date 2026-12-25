# U-Boot sur le Xiaomi 12T Pro (diting) — expérimental

But : démarrer comme sur un PC. ABL (signé, irremplaçable) lance U-Boot depuis
`boot_a`, U-Boot affiche un menu puis charge un noyau rangé dans un fichier.

```
ABL → U-Boot (boot_a) → menu → noyau dans /boot → Arch
```

**Installé dans `boot_a` le 24 déc. 2026** : démarrage normal, slot marqué comme réussi, aucun service en échec. C'est
tout récent : garder les images de retour sur le PC.

## État

| Étape | Contenu | État |
|---|---|---|
| 1 | Menu à l'écran et boutons | ✅ essayé sur le téléphone le 23 déc. 2026 ; journal en mémoire **perdu au redémarrage** (`pstore` vide), lire à l'écran |
| 2 | Lire l'UFS, **sans écriture possible** | ✅ essayé sur le téléphone le 24 déc. 2026 |
| 3 | Démarrer le noyau de `/boot` | ✅ essayé sur le téléphone le 24 déc. 2026, avec `fastboot boot` puis depuis `boot_a` |
| 4 | Device tree de `/boot`, démarrage automatique, noyau de secours | ✅ essayés sur le téléphone le 24 déc. 2026 |
| 5 | Recovery : menu tactile, console série et SSH par USB | ✅ essayée sur le téléphone le 24 déc. 2026, avec `fastboot boot` |
| 6 | USB hôte dans U-Boot, démarrage depuis une clé | ✅ essayé sur le téléphone le 24 déc. 2026 (Snake sur une clé FAT32, simple adaptateur), avec `fastboot boot` puis depuis `boot_a` |

## Contenu

- `construire.sh` : télécharge U-Boot (commit figé), applique `patches/`, produit `out/boot-uboot.img`. Ne flashe rien, et s'arrête si une option capable d'écrire sur le stockage est activée.
- `patches/0001` : horloges et broches du SM8450/SM8475, d'après les pilotes Linux.
- `patches/0002` : trace à l'écran et en mémoire (`DITING_FBTRACE`), essais par étape (`DITING_STOP_AT`), redémarrage à chaud, zones `no-map` interdites d'accès.
- `patches/0003` : bouton volume haut (GPIO 6 du PM8350, que U-Boot ne connaissait pas).
- `patches/0004` : le menu boucle, du dernier choix au premier et inversement.
- `patches/0005` : UFS du SM8475 (réglages du PHY et horloges d'après Linux), lecture seule, vitesse limitée.
- `patches/0006` : commande `reboot_mode bootloader`, pour repasser en fastboot depuis le menu.
- `patches/0007` : commande `abl_fdt`, qui complète le device tree de `/boot` avec les données d'ABL.
- `patches/0008` : commande `banner`, le bandeau « SECOURS ».
- `patches/0009` : commande `graphical_menu`, le menu plein écran (cartes, icônes, couleurs). Mêmes choix que
  `bootmenu`, qui reste en repli ; l'apparence se règle dans `diting.env` : `menu_N=icône,couleur,description`.
  Essayé sur le téléphone le 24 déc. 2026.
- `patches/0010` : USB en mode hôte (répéteur PTN3222, broches du PM8350C, commande `usb_port`).
- `patches/0011` : arguments de démarrage supplémentaires pour `abl_fdt`.
- `patches/0012` : commande `usb_vbus`, le 5 V du port USB-C.
- `patches/0015` : `abl_fdt` recopie aussi l'adresse Bluetooth (`local-bd-address`).
- `patches/0014` : alimentation L2B (3,07 V) du répéteur USB, demandée au RPMh.
- `patches/0013` : horloge de référence et remise à zéro du PHY eUSB2, comme dans le noyau de Xiaomi.
- `outils/icones.py` : dessine les icônes de `0009`.
- `linux/` : outil, service et avertissement pour le noyau de secours, à installer sur le téléphone.
- `linux/diting-recovery` et `linux/recovery/` : la [recovery](#recovery), menu tactile, console et SSH par USB, sans démarrer le système.
- `diting.config`, `diting.env` : options et menu.

Le device tree n'est pas dans l'image : ABL transmet celui de `vendor_boot`, le même que pour Linux.

## Lecture du stockage

Rien n'est lu avant un choix dans le menu, ou la fin du compte à rebours.

| Choix | Effet |
|---|---|
| Linux | par défaut au bout de 5 s : noyau, initramfs et device tree de `/boot` ; essaie le secours si un fichier manque |
| Noyau de secours | les mêmes fichiers, pris dans `/boot/secours` |
| Recovery | noyau et initramfs de la partition `recovery_a`, sinon de `recovery_b`, sinon de `/boot/recovery`, sans démarrer le système |
| Clé USB | système d'une clé, voir [plus bas](#clé-usb) ; sans système dessus, affiche l'état du port |
| Linux (vendor_boot) | noyau de `/boot`, device tree d'ABL tel quel (ce qui a été validé en premier) |
| Stockage | affiche la puce et ses unités, puis `/boot` et `/boot/secours` |

Le device tree vient de `/boot/dtbs` ; `abl_fdt` y recopie ce qu'ABL a calculé : les plages de mémoire, la
ligne de commande et le reste de `/chosen`, les propriétés de la racine. La ligne de commande reste donc celle
de `vendor_boot`. Pour vérifier sous
Linux qu'on est passé par U-Boot : `cat /proc/device-tree/chosen/u-boot,version`.

`abl_fdt` recopie aussi l'adresse Bluetooth (`patches/0015`, compilé le 25 déc. 2026, **pas encore essayé sur le
téléphone**). La puce n'en a pas de valide : `diting-mkbootimg` l'écrit (`local-bd-address`) dans le device tree de
`vendor_boot` seulement, pas dans celui de `/boot/dtbs`. Sans elle, le Bluetooth disparaît, voir
[pieges.md](../docs/pieges.md). Si `vendor_boot` ne la contient pas, U-Boot l'affiche et démarre quand même.

### Noyau de secours

`linux/diting-secours enregistrer` copie le noyau en cours, son initramfs, son device tree et ses modules. Il
refuse si le noyau de `/boot` n'est pas celui qui tourne : on ne garde que ce qui a démarré. Le service
`linux/diting-modules-secours.service` remet les modules en place si `pacman` les a retirés.

Pour savoir qu'on est sur le secours : U-Boot dessine un grand bandeau orange « SECOURS » pendant le démarrage,
puis pose `diting,secours` dans `/chosen`. Sous Linux, `diting-secours avis` (lancé à l'ouverture de la session
par `linux/diting-secours-avis.desktop`, à copier dans `/etc/xdg/autostart/`) affiche un avertissement qui reste
jusqu'à ce qu'on le ferme, et `diting-secours etat` le dit en ligne de commande.

U-Boot n'écrit rien, il ne peut donc pas compter les échecs : un noyau qui démarre puis se bloque demande un
power maintenu, puis le choix du secours dans le menu. Seul un fichier absent ou illisible fait passer au
secours tout seul.

### Recovery

Pour réparer le système quand Linux ne démarre plus, même avec le noyau de secours. Elle tient dans un
initramfs : `userdata` n'est pas monté. Essayés sur le téléphone le
24 déc. 2026, avec `fastboot boot` : menu à l'écran, tactile, console série et SSH.

Sur le téléphone, depuis le dépôt, puis après chaque mise à jour du noyau qui a bien démarré :

```sh
sudo uboot/linux/diting-recovery installer
sudo diting-recovery construire
```

L'écran affiche de gros boutons (au doigt, ou volume puis power) : vérifier le disque, monter, démonter, voir les
derniers paquets changés, redémarrer, fastboot, éteindre. Ces boutons ne demandent pas de mot de passe et ne
donnent pas accès aux fichiers.

Pour la console : choisir Recovery dans le menu de U-Boot, brancher le câble, puis sur le PC : `sudo picocom -b 115200 /dev/ttyACM0`.
L'entrée du menu demande un U-Boot reconstruit (`uboot/construire.sh`) : l'essayer d'abord avec
`fastboot boot uboot/out/boot-uboot.img`, avant de reflasher `boot_a`.

La console demande un mot de passe (`alarm` par défaut ; `sudo diting-recovery mot-de-passe` puis `construire` pour
le changer), puis donne un accès root. Il ne protège pas contre qui flashe le téléphone
(bootloader déverrouillé) : `userdata` n'est pas chiffré.

**Par SSH**, avec le même mot de passe : sur le PC, `ip link` donne le nom de l'interface USB, puis
`sudo ip addr add 172.16.42.2/24 dev <interface>` et `ssh root@172.16.42.1`.

| Commande | Effet |
|---|---|
| `monter` | monte le système sur `/mnt` ; ensuite `chroot /mnt /bin/bash` |
| `demonter` | à faire avant de redémarrer |
| `e2fsck -f /dev/disk/by-partlabel/userdata` | vérifie le disque, démonté |
| `pacman …` | pacman embarqué, sur le système monté ; par exemple `pacman -U /mnt/var/cache/pacman/pkg/<paquet>` |
| `internet` | passe par la connexion du PC (voir ci-dessous) |
| `vers-fastboot` | redémarre en fastboot |
| `reboot -f` | redémarre |

Les paquets du cache s'installent sans réseau. Pour télécharger, sur le PC : `ip link` donne le nom de
l'interface USB, puis `sudo ip addr add 172.16.42.2/24 dev <interface>` et
`tools/diting-share-internet.sh on` du dépôt diting-ubuntu. Sur la recovery : `internet`.

#### Dans la partition `recovery_a`

`/boot/recovery` est dans `userdata` : si ce système de fichiers est abîmé, la recovery est perdue avec lui.
`sudo diting-recovery partition` en met une copie dans `recovery_a`, que U-Boot essaie en premier. Écrite et
démarrée sur le téléphone le 24 déc. 2026 ; le cas d'un `userdata` détruit n'a été essayé que dans QEMU. À relancer
après chaque `construire`.

- L'original est sauvegardé une fois dans `/var/lib/diting/recovery_a-origine.img` : le copier sur le PC.
  `recovery_b` n'est pas touchée, sauf avec `sudo diting-recovery partition b` (copie de rechange).
- La signature AVB de Xiaomi est gardée en fin de partition, au cas où ABL refuserait de démarrer sans elle.
- ABL ne sait pas démarrer cette partition : elle ne sert qu'à U-Boot.
- Retour en arrière, en fastboot : `fastboot flash recovery_a recovery_a-origine.img`.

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
  valeurs de Linux. La liaison avec une vraie puce ne se simule pas : elle a été validée sur le téléphone.

Premier essai sur le téléphone, le 24 déc. 2026 : arrêt avec -110 après `reset`. Trois écarts avec le pilote de
Xiaomi ont été corrigés ensemble, et le deuxième essai a réussi (on ne sait pas lequel comptait) : le PHY est maintenant arrêté et remis à
zéro avant d'être réglé, la table de réglages est complète même à basse vitesse, et le PHY est préparé
avant la remise à zéro du contrôleur. Si le PHY ne démarre pas, l'écran affiche ses registres, les horloges et l'état des
régulateurs du PM8350.

## Installer U-Boot dans `boot_a`

Installé et démarré le 24 déc. 2026. À faire après plusieurs jours sans souci avec `fastboot boot`, et avec sur le PC les images `boot` et
`vendor_boot` qui marchent. U-Boot remplace le noyau de la partition `boot` du slot actif ; `vendor_boot` reste
nécessaire (device tree de U-Boot et ligne de commande) et `userdata` n'est pas touché.

```sh
fastboot getvar current-slot
fastboot flash boot_a boot-uboot.img
fastboot reboot
```

Au premier démarrage, vérifier `systemctl status diting-boot-successful`. S'il échoue avec « bad partition entry
CRC », ABL a laissé la table de secours incohérente en flashant : `sudo diting-reparer-gpt --reparer`, puis
`sudo systemctl restart diting-boot-successful`. Sans cela, ABL abandonne le slot au bout de 7 démarrages.

Retour en arrière, depuis le fastboot d'ABL (volume bas et power) : `fastboot flash boot_a boot.img`.

Ensuite :

- une mise à jour du noyau n'a plus besoin de `diting-install-bootimg`, qui refuse d'ailleurs d'écraser U-Boot
  (`diting-device` 0.1.25-6 ou plus récent ; les versions d'avant l'écrasent sans prévenir) ;
- après une mise à jour qui a bien démarré : `sudo diting-secours enregistrer` ;
- un changement de `/etc/diting/cmdline` n'a d'effet qu'une fois `vendor_boot` réécrit.

## Clé USB

Essayé sur le téléphone le 24 déc. 2026 avec le Snake ci-dessous ; un système complet sur la clé reste à essayer. U-Boot prend la première partition (FAT32 ou ext4, sur les deux premiers disques USB) qui
contient `/boot/vmlinuz-linux-diting`, avec l'initramfs et le device tree aux mêmes chemins que sur le téléphone.
Cette partition devient la racine de Linux (`root=PARTUUID=…`), et le port reste en mode hôte.

- **Vitesse** : le noyau de la clé peut être compressé avec `gzip`, sous le même nom ; U-Boot le reconnaît (64 Mio au plus
  une fois décompressé). Vérifié dans QEMU. L'écran affiche le débit de chaque lecture (`bytes read in … ms`).
- **Alimentation** : sous Linux, c'est le firmware de l'ADSP qui fournit le 5 V. Dans U-Boot, `usb_vbus on` (`patches/0012`)
  l'active dans le PM8350B, seulement si un accessoire est détecté et si le port n'est pas déjà alimenté. Le courant est
  coupé si on ne démarre pas sur la clé. Registres trouvés en comparant `/sys/kernel/debug/regmap/0-03/registers` avec
  et sans clé : `2750` (commande), `2910` (5 V présent), `2b08` et `2b0b` (accessoire). Essayé avec un simple
  adaptateur : la clé est alimentée par le téléphone.
- **Répéteur PTN3222** : ABL ne laisse son alimentation L2B allumée qu'après avoir servi au fastboot. Sans elle, la clé
  marchait avec `fastboot boot` mais pas depuis `boot_a` (`VBUS: on`, `device absent`, constaté le 24 déc. 2026). U-Boot
  l'allume donc lui-même (`patches/0014`), et c'est sa seule demande au RPMh. Essayé depuis `boot_a` le 24 déc. 2026. La ligne
  `USB supplies:` montre l'état des quatre alimentations de l'USB ; les trois autres sont lues, jamais modifiées.
- Noyau de Xiaomi (`MiCode/Xiaomi_Kernel_OpenSource`, `bsp-diting-s-oss`, et `MiCode/kernel_devicetree`, `diting-s-oss`) :
  le 5 V y est aussi laissé au firmware de l'ADSP. Il règle en plus le répéteur par I2C en mode hôte (`06`=40, `07`=22,
  `08`=63, `0a`=03). Pas repris : le pilote I2C de U-Boot (`QCOM_GENI`) lit tous les QUP au démarrage, dont certains sont
  réservés au monde sécurisé. À reconsidérer si la clé est détectée mais instable.
- U-Boot est construit sans le mode périphérique : le téléphone ne peut pas se présenter comme un disque, et la lecture
  seule du stockage interne est inchangée.

Pour essayer sans installer un système, `linux/jeu/` fabrique un Snake : un initramfs sans racine, donc une clé FAT32
ordinaire suffit. Sur le téléphone, `sudo uboot/linux/jeu/diting-jeu`, puis copier le dossier `boot` obtenu à la racine
de la clé. Le bas de l'écran dit si Linux voit lui aussi la clé, ce qu'il faudra pour y mettre un vrai système.

Sans clé détectée, l'écran affiche une ligne `port power …, device …` : « absent » indique plutôt le courant ou le
câble, « disabled » plutôt le PHY ou le répéteur, « controller not started » une erreur affichée plus haut.

## Slot `b` en secours

Essayé sur le téléphone le 24 déc. 2026 : Linux démarre et fonctionne depuis le slot `b`. Il sert si `boot_a` ou
`vendor_boot_a` est abîmé, ou si ABL abandonne le slot `a`. `userdata` est commun aux deux slots.

Ceci **remplace le démarrage d'Android** du slot `b` : garder sur le PC les images `boot_b`, `vendor_boot_b` et `dtbo_b`
d'origine. Vérifier d'abord que les firmwares de démarrage (`xbl`, `xbl_config`, `abl`, `tz`, `hyp`…) sont identiques
sur `a` et `b` : ils l'étaient ici. Puis, sous Linux, démarré sur `a` :

```sh
for p in boot vendor_boot dtbo; do
	sudo dd if=/dev/disk/by-partlabel/${p}_a of=/dev/disk/by-partlabel/${p}_b bs=4M conv=fsync
	sudo cmp /dev/disk/by-partlabel/${p}_a /dev/disk/by-partlabel/${p}_b && echo "$p : copie ok"
done
sudo diting-recovery partition b
```

Changer de slot, en fastboot : `fastboot set_active b` (ou `a`), puis `fastboot reboot`. Ensuite, réparer la table de
secours comme après un flash (`diting-reparer-gpt`).

Ne recopier un nouvel U-Boot ou un nouveau `vendor_boot` sur `b` qu'après l'avoir validé sur `a`.

## Passer en fastboot

Depuis le menu de U-Boot : « Fastboot » (essayé le 24 déc. 2026). U-Boot écrit la demande dans le PMIC, au même endroit que Linux,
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

Sans appui, elle démarre Linux au bout de 5 s. Si rien ne se passe après 3 minutes, power maintenu.

Pas de journal après coup : U-Boot l'écrit dans la zone ramoops, mais `pstore` est vide au démarrage suivant
(essayé le 23 déc. 2026, redémarrage « à chaud » compris). En cas de blocage, noter la dernière ligne affichée.

`fastboot boot` n'écrit pas l'image, mais ABL peut toucher aux indicateurs du slot dans la GPT : vérifier ensuite
`diting-boot-successful`.

Boutons : volume haut/bas pour se déplacer (le menu boucle), power pour valider. « Exit » ramène au menu.
Pour sortir : « Redémarrer » dans le menu, ou power maintenu.

## Pistes

- USB dans U-Boot, pour voir le stockage depuis le PC même si Linux ne démarre pas.
- Dépôt pacman signé pour `linux-diting`, pour que `pacman -Syu` suffise (remis à plus tard).
- Android au menu : pas prévu. `userdata` appartient à Arch, et ABL lance Android mieux que U-Boot, depuis le slot `b`.

Limite de l'essai QEMU : il vérifie le démarrage, l'affichage et le menu, pas
les pilotes du SM8475 (horloges, broches, boutons du PMIC).
