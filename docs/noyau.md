# Noyau `linux-diting` 7.4

Version par défaut du dépôt depuis le 23 déc. 2026 (avant : 7.2.10, étiquette git `noyau-7.2.10`).
Retour au [README principal](../README.md).

## État

| Point | État sur le téléphone |
|---|---|
| Démarrage, Plasma Mobile, Wi-Fi | ✅ 7.4-5 |
| Stockage UFS en `strict` | ✅ 16 Go lus à 1,5 Go/s, tous les compteurs d'erreur à 0 |
| Caméra, ICP et BPS | ✅ 7.4-5 (nœud ICP activé à la main), essayée le 23 déc. 2026 |
| Stabilité | ✅ une nuit complète (8 h 30, 24 déc. 2026) sans plantage ni erreur UFS, sur la 7.4-5 avec le correctif du tas audio (voir plus bas). La 7.4-10, qui l'intègre, démarre avec tous les contrôles bons ; durée à confirmer |
| Bureau, son, extinction de l'écran | ✅ 7.4-5 avec le correctif du tas audio, essai court le 23 déc. 2026 |
| Appels, Waydroid | à vérifier |
| Autonomie en veille | 🟡 100 → 83 % en 8 h 30, écran éteint, soit environ 2 % par heure (7.4-5 en `strict`) ; pas de mesure en `timeout` pour comparer |

**Ne pas utiliser les versions 7.4-1 à 7.4-9** : un plantage a coupé une mise à jour de pacman et tronqué des
fichiers. La 7.4-10 réunit les corrections ci-dessous ; installée et vérifiée sur le téléphone le 24 déc. 2026.

## Contenu du paquet

Dans `pkgbuilds/linux-diting/` :

- `apply-series.sh` applique la série diting-ubuntu puis les patches `09xx`, sans tolérance sur le
  contexte (`-F0`) ;
- `ports/7.4/` contient les patches portés (même nom que l'original), `skip` (à ne pas appliquer) et
  `fixups.patch` (corrections de compilation) ;
- [PATCHES.md](../pkgbuilds/linux-diting/PATCHES.md) décrit chaque patch `09xx`.

En portant un patch, vérifier **où** il atterrit, pas seulement qu'il s'applique : des tableaux voisins
ont le même contexte. Le portage de `0092` avait ainsi réglé l'A702 au lieu de l'A730, et celui de
`0083` le décodeur `milos` au lieu de `sm8550` (corrigés en 7.4-6).

## Compilation par GitHub Actions

- `noyau.yml` : à chaque changement du paquet, environ une heure. Le paquet est dans les artefacts du run.
- `veille-noyau.yml` : chaque lundi à 06:37 (Madagascar), cherche une version stable non rc plus récente,
  applique la série et compile. Une étiquette `noyau-<version>` marque les versions construites ; un
  patch qui ne s'applique plus fait échouer le run.

- `rapport-noyau.yml` : avec chaque build, un rapport compare la nouvelle version à celle du PKGBUILD :
  correctifs tombés dans une autre fonction ou à un endroit douteux, mémoire réservée du DTB, pilotes
  sensibles modifiés (UFS, son, affichage, alimentation, modem, caméra). Il est dans le résumé du run et dans
  l'artefact `rapport-<version>`. Il n'arrête jamais le build ; le lire **avant** d'installer.

Un build réussi ne prouve pas que le noyau marche sur le téléphone.
Le rapport ne le prouve pas non plus : il dit où regarder.

## Installation

Sur le PC, télécharger le dernier paquet construit :

```sh
gh run download -R rakhenmanoa/alarm-xiaomi-diting "$(gh run list -R rakhenmanoa/alarm-xiaomi-diting -w noyau.yml -b main -s success -L 1 --json databaseId -q '.[0].databaseId')" -D ~/noyau
```

Garder sur le PC les images de démarrage qui marchent, pour pouvoir revenir en arrière. Copier le
paquet sur le téléphone, puis :

```sh
sudo pacman -U linux-diting-*.pkg.tar.*
sudo mkinitcpio -P
sudo ls -l /boot/diting    # dossier réservé à root
sudo diting-install-bootimg
sudo reboot
```

Avec U-Boot dans la partition `boot` ([uboot/README.md](../uboot/README.md)), cette dernière commande n'est pas nécessaire : U-Boot
lit le noyau directement dans `/boot`.

`/boot/diting` doit contenir `boot.img` et `vendor_boot.img`, datés de l'instant. Pas besoin de fastboot.

Avec U-Boot, un nouveau noyau qui marche bien devient le secours avec `sudo diting-secours enregistrer`. S'il se
bloque : power maintenu, puis « Linux, noyau de secours » dans le menu, sans PC ni fastboot.

## Vérifications

```sh
uname -r
sudo dmesg | grep -E 'staying strict|Forcing sync_state'
sudo cat /sys/kernel/debug/ufshcd/1d84000.ufshc/stats
cat /sys/bus/platform/devices/3d00000.gpu/power/autosuspend_delay_ms
systemctl status camera-icp
```

Attendu : `staying strict` et aucun `Forcing sync_state` ; tous les compteurs UFS à 0, sauf
`Logical Unit Resets: 1` (remise à zéro du démarrage) ; `1000`.

## `sync_state` : toujours `strict`

Les images de démarrage demandent `fw_devlink.sync_state=timeout` : vers 20 s, le noyau relâche de force
les votes que le bootloader a laissés sur les horloges, les alimentations et les bus. La liaison UFS
décroche alors quelques secondes après, et le téléphone se fige à chaque reprise. Vu en 7.2.10 et en
7.4, même quand l'UFS vote lui-même pour ses tensions (`0937`).

Le patch `0938` traite `timeout` comme `strict`, quelle que soit l'image. `/proc/cmdline` affiche donc
toujours `timeout`. En contrepartie, certains votes restent au maximum (consommation au repos à mesurer).
`fw_devlink.sync_state=force-timeout` rend l'ancien comportement, pour les essais.

Reste à trouver quel fournisseur est en cause : `gcc`, `gpucc`, `mc_virt` ou `aggre2`.

## Le tas audio de l'ADSP (plantages de la 7.4-1 à la 7.4-9)

Le nœud `adsp-rpc-remote-heap` (12 Mio) était `reusable` : Linux pouvait prêter ses pages aux applications.
Jusqu'à la 7.2, `fastrpc` y réservait la mémoire avant de la donner au DSP. Depuis la 7.4, il donne toute la
zone au DSP dès le démarrage, sans la réserver. Dès que Linux réutilisait une de ces pages, il plantait
(`synchronous external abort`), sur n'importe quel programme. Trace du 23 déc. 2026 : effacement d'une grande
page à l'adresse `0xff203000`, dans la zone `0xff000000`–`0xffbfffff`. Le patch `0941` passe la zone en `no-map`,
comme les autres device trees de la 7.4.

Vérifier que la protection est active (`no-map` attendu, jamais `reusable`) :

```sh
ls /proc/device-tree/reserved-memory/adsp-rpc-remote-heap/ | grep -E 'no-map|reusable'
```

Corriger le DTB d'une version antérieure sans recompiler, puis reconstruire et écrire les images :

```sh
D=/boot/dtbs/qcom/sm8475-xiaomi-diting.dtb; N=/reserved-memory/adsp-rpc-remote-heap
sudo fdtput -d $D $N reusable
sudo fdtput -ts $D $N no-map ""
```

## Fréquence de l'UFS

Linux fait varier l'horloge de l'UFS entre 75 et 300 MHz, valeurs du SM8450. Le device tree Xiaomi du SM8475
donne 75 et **850 MHz**, avec une tension plus élevée au-dessus de 600 MHz. 300 MHz suffit pour environ
1,5 Go/s en lecture. Ne pas monter plus haut sans demander aussi la tension et la bande passante
correspondantes. Le palier de 150 MHz vient du patch `0937` ; ni Android ni la 7.2.10 ne l'utilisent, et ce
patch n'a pas réglé les décrochages : à retirer s'il ne prouve pas son utilité.

## Mémoire de TrustZone

Linux 7.4 a retiré de `sm8450.dtsi` les nœuds `trusted_apps_mem` (`0xea000000`, 57 Mio) et
`trusted_apps_ext_mem` (`0xed900000`, 59 Mio). Le patch `0940` les
réserve de nouveau, par prudence. Ce n'est **pas** la cause des plantages : `/proc/iomem` montre que le
bootloader ne donne déjà pas cette plage à Linux (`System RAM` s'arrête à `0xe9ffffff` et reprend à `0xf4600000`).
Voir aussi [ram/README.md](../ram/README.md).

À chaque nouvelle version, comparer les `reserved-memory` du DTB avec la version précédente :

```sh
fdtget -l /boot/dtbs/qcom/sm8475-xiaomi-diting.dtb /reserved-memory
```

## Plantage ou gel : récupérer la trace

`ramoops` est intégré au noyau (rien dans `lsmod`). **Sur le diting, `pstore` est resté vide à chaque essai** (23 déc. 2026), même
après un redémarrage tout seul ; la trace qui a servi venait de `dmesg`, lu par SSH juste après le plantage. Garder donc
une session ouverte : `ssh -t alarm@… 'sudo dmesg -w' | tee trace.txt`. Un redémarrage forcé avec power peut effacer la
mémoire ; faire redémarrer le noyau tout seul :

```sh
sudo sysctl kernel.panic_on_oops=1 kernel.panic=5
```

Après le plantage :

```sh
sudo sh -c 'cat /sys/fs/pstore/* /var/lib/systemd/pstore/* /var/lib/systemd/pstore/*/* 2>/dev/null' | tail -120
```

## Mise à jour de pacman coupée par un plantage

Le bureau peut ne plus démarrer parce que des fichiers sont tronqués, pas à cause des nouveaux paquets.
Revenir d'abord sur un noyau stable, puis :

```sh
sudo rm -f /var/lib/pacman/db.lck                         # seulement si aucun pacman ne tourne
sudo find /var/lib/pacman/local -type f -size 0           # fiches vides (normal pour les paquets sans fichier)
sudo pacman -Qkk 2>&1 | grep tailles | grep ' /usr/'      # fichiers tronqués, plusieurs minutes
pacman -Qu                                                # ce qui manque : finir avec « pacman -Su »
```

Réinstaller les paquets abîmés depuis `/var/cache/pacman/pkg`. Si la fiche d'un paquet est vide, pacman
annonce des conflits de fichiers : `pacman -U --overwrite 'usr/*' <paquet>`, pour ce paquet seulement.

## Revenir à la version précédente

En fastboot, avec les images gardées sur le PC, si les modules de cette version sont encore dans
`/usr/lib/modules` :

```sh
fastboot flash boot_a boot.img
fastboot flash vendor_boot_a vendor_boot.img
fastboot reboot
```

Adapter `_a` au slot actif (`fastboot getvar current-slot`). Pacman retire les modules de l'ancienne
version à la mise à jour : en garder une copie avant (`/usr/lib/modules/7.2.10-diting`). Ne jamais
utiliser `fastboot -w`, qui efface les données.
