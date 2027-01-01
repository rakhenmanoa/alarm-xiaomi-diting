# D'où viennent les pilotes — alarm-diting

Qui a fait quoi, et ce que ce dépôt a ajouté. Retour au [README principal](../README.md).

## La base : diting-ubuntu

[royka1/diting-ubuntu](https://github.com/royka1/diting-ubuntu), épinglé au commit `c68ff47`, fournit
**96 patches noyau** (`0001` à `0096`) :

| Auteur (en-tête des patches) | Patches |
|---|:---:|
| royka1 | 81 |
| ZXlieC / Nazar Kompanets (même adresse) | 11 |
| Aaron Bockelie | 4 |

Ils apportent le support de base du téléphone : dalle « 36 02 0b », tactile ST, GPU, Wi-Fi, modem et IPA,
audio et appels, capteurs, caméra principale et ultra grand-angle, décodage vidéo. L'extraction du firmware, les
topologies audio et une partie des services viennent aussi de là (`diting-device`, `firmware-xiaomi-diting`).

Pour Linux 7.4, 9 de ces patches sont écartés : déjà dans Linux, ou regroupés dans un autre. Une partie des
autres a été **réécrite ici** pour la 7.4 (`pkgbuilds/linux-diting/ports/7.4/`).

## Ce que ce dépôt a ajouté au noyau

**44 patches** (`0900` à `0945`, sans `0909` ni `0921`), décrits un par un dans
[PATCHES.md](../pkgbuilds/linux-diting/PATCHES.md). `0910` et `0930` ne sont plus nécessaires en 7.4.

| Domaine | Patches | Contenu |
|---|---|---|
| Écran et tactile | `0900`–`0902`, `0916`, `0917`, `0923`–`0925` | tactile Goodix GT9916, dalle « 42 02 0a », DSC, luminosité, HBM, reprise après erreur |
| Son et vibreur | `0903`, `0904`, `0941` | ports des micros, pilote du vibreur, mémoire du processeur audio |
| Caméras | `0905`–`0908`, `0911`, `0912`, `0936`, `0942`, `0944` | pilotes IMX596 et GC02M1, mode 50 Mpx et gain du HP1, flash, données de phase |
| ISP matériel | `0934`, `0935`, `0939`, `0943`, `0945` | pilote ICP, BPS et IPE |
| Capteurs et connectique | `0910`, `0913`–`0915` | capteurs, infrarouge, thermistances, USB hôte |
| Empreintes et TrustZone | `0918`–`0920`, `0922`, `0940` | QSEECOM, alimentations du capteur, mémoire protégée |
| Performances et énergie | `0926`–`0929`, `0931`–`0933` | bande passante du GPU et des CPU, modèle d'énergie, profils de consommation |
| Mémoire et stockage | `0930`, `0937`, `0938` | 512 Mio rendus à Linux, tensions de l'UFS, `sync_state` strict |

Certains partent du travail d'autres personnes :

- `0934` : RFC de Bryan O'Donoghue (Linaro) pour l'ICP, complétée ici par la couche HFI et le BPS
  ([détails](isp-materiel.md)) ;
- `0918` : pilote QSEECOM de Dawid Wróbel, rétroporté depuis `samcday/linux` ;
- `0905` : pilotes écrits sur le modèle de celui du S5K4H7 ;
- `0910` : rétroportage de Linux 7.3.

## Hors du noyau

| Paquet | Origine |
|---|---|
| `diting-rtc`, `diting-lever-reveil`, `diting-qseecomd`, `diting-waydroid-ram`, `plasma-mobile-diting-addons` | ce dépôt |
| `charge-diting` | adapté de [charge-oneplus](https://github.com/rakmahefa/charge-oneplus) (OnePlus 8, MIT) ; propriétés du firmware tirées du pilote `qti_battery_charger.c` de [Xiaomi](https://github.com/MiCode/Xiaomi_Kernel_OpenSource/tree/bsp-diting-s-oss) (GPL-2.0) |
| `libcamera-diting` | [libcamera](https://libcamera.org), patches de diting-ubuntu, et 25 patches de ce dépôt (`0005` à `0029`) |
| `plasma-camera-diting`, `plasma-mobile-diting` | KDE, avec des patches de ce dépôt |
| `diting-device`, `firmware-xiaomi-diting` | diting-ubuntu, adaptés à Arch |
| `hexagonrpc-diting`, `libva-v4l2-stateful-diting` | projets d'origine, avec les patches de diting-ubuntu |
| `libssc`, `iio-sensor-proxy-diting`, `fastrpc-diting` | projets d'origine, empaquetés ici |
| `qrtr`, `rmtfs`, `tqftpserv` | [linux-msm](https://github.com/linux-msm) |
| `mkbootimg-aosp` | Android (AOSP) |
| `modemmanager-fix` | ModemManager : correctif officiel de Dan Williams (aussi dans diting-ubuntu), et un second pour les données mobiles |

`uboot/` : [U-Boot](https://source.denx.de/u-boot/u-boot), avec les patches de ce dépôt.

Les firmwares sont ceux de Xiaomi et Qualcomm, extraits de **votre** téléphone. Ils ne sont pas dans ce dépôt.
