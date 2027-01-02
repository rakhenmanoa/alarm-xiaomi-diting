# ISP matériel (ICP / BPS / IPE) — état des lieux

Retour au [README principal](../README.md) · [scoreboard](../scoreboard.md) · [récapitulatif et reprise](isp-reprise.md).

Aujourd'hui libcamera traite les images brutes sur le CPU (ISP logiciel). Le diting a
pourtant un vrai ISP matériel hors ligne : un cœur de contrôle **ICP** (Xtensa LX7) qui fait
tourner un firmware, et deux moteurs, **BPS** (Bayer) et **IPE** (post-traitement).
Cette page note ce qu'on sait du matériel ; le pilote V4L2 du BPS (utilisable depuis le
23 nov. 2026) est décrit dans [isp-pilote.md](isp-pilote.md).

## État upstream (16 nov. 2026)

- **ICP + BPS + IPE** : RFC « very loose » de Bryan O'Donoghue (Linaro, 3 juil. 2026, v1),
  pour le x1e80100 seulement. Elle démarre l'ICP et échange en HFI, mais ne traite aucune
  trame (l'envoi de trame du BPS est désactivé par un `#if 0`, la destruction d'un handle
  échoue). Rien de fusionné.
- **OPE** (autre moteur, puces d'entrée de gamme) : série de Loïc Poulain, v5 le
  24 juil. 2026, famille Agatti. Fonctionne, mais ne concerne pas le SM8475.

Il n'existe donc pas encore de pilote à adapter « tel quel » : ce qui suit prépare le terrain.

## Ce qu'on a vérifié sur le diting

Source : device tree Android (`vendor_boot_a.img`, bloc « Cape SoC »), lu avec
`tools/dt-inventaire.py`, et le firmware du `vendor` de la sauvegarde HyperOS.

| Élément | diting (SM8475) | RFC (x1e80100) |
|---|---|---|
| Cœur ICP | `qcom,cam-lx7`, 1 BPS, 1 IPE | ICP |
| Registres ICP | `lx7_csr` 0xac01000 (0x400), `lx7_cirq` 0xac01800 (0x400), `lx7_wd0` 0xac04000 (0x1000) | ICP à 0xac01000 |
| BPS | `qcom,cam-bps680` à 0xac2c000 (0x7800) | BPS à 0xac2c000 |
| IPE | `qcom,cam-ipe680` à 0xac42000 (0x16000) | non détaillé |
| Interruption ICP | SPI 463, nom `lx7` | IRQ index 0 |
| CPAS | 0xac13000, caméra NoC 0xac19000, RPMh 0xbbf0000, SPI 459 | — |
| Interconnects | `cam_ahb`, `cam_hf_0`, `cam_sf_0`, `cam_sf_icp` | `ahb`, `hf_0`, `sf_0`, `sf_icp` |
| Firmware | `CAMERA_ICP` (`.mdt` + segments `.b00`…`.b21`), chargé par PIL (`icp_use_pil`) | `CAMERA_ICP.mdt`, chargé via `qcom_scm_pas_auth_and_reset` |
| Taille du firmware | 0x700000 (7 Mo, segments du `.elf` et région IOMMU `fw_uncached`) | 7 340 032 octets |
| Zone réservée du firmware | `camera_region@9f500000`, 0x800000 (8 Mo), `no-map` : le firmware (7 Mo) y tient | zone de 8 Mo à 0x8e100000 |

Les adresses de l'ICP et du BPS, les noms d'interconnects et la taille du firmware sont
identiques. Les horloges ont les mêmes fonctions avec des noms légèrement différents
(BPS : `bps_ahb`, `bps_fast_ahb`, `bps`, `cpas_bps` ; IPE : `ipe_nps_ahb`,
`ipe_nps_fast_ahb`, `ipe_pps_fast_ahb`, `ipe_nps`, `ipe_pps`, `cpas_ipe_nps`).

Flux IOMMU de l'ICP (SID, masque 0x420 ou 0x400) : `0x2000 0x2020 0x2040 0x2060 0x2080
0x2100 0x2120 0x2400 0x2420 0x2440 0x2460 0x2480 0x2500 0x2520`.

## Ce qui reste inconnu

1. ~~`pas-id`~~ **Trouvé : 33**, comme le x1e80100. Le pilote caméra Android
   (`drivers/cam_icp/icp_hw/lx7_hw/lx7_core.h`, `CAM_FW_PAS_ID 33`) charge le firmware avec
   `qcom_mdt_load()` puis `qcom_scm_pas_auth_and_reset(33)`, exactement comme la RFC.
2. **Mémoire HFI** : la RFC demande une deuxième `memory-region` (pool `shared-dma-pool`
   d'environ 272 Mo). Android n'en déclare pas de dédiée, il alloue dynamiquement. Il faudra
   en créer une dans le DTS, et vérifier que `camera_region@9f500000` n'est pas déjà
   déclarée autrement dans `sm8450.dtsi`.
3. **Compatibilité du HFI** : même taille et même chargeur ne prouvent pas que le firmware du
   SM8475 parle le même protocole que celui du x1e80100. Indice favorable : la chaîne de
   version du firmware du diting (`CICP.FW.5.0.0006_TZ_ABORT`, segment `.b08`) est de la même
   branche 5.0 que celui de la RFC (`CICP.FW.5.0-00020`, compilé le 8 fév. 2023), avec le même
   format de ligne de journal (`...,BUILD_TIME: ...,CACHE_ENABLED`). Le numéro de build
   diffère, et le suffixe `_TZ_ABORT` est inexpliqué. Seul un démarrage réel tranchera.
4. **Numéros d'horloges** (`camcc`, `gcc`) du DT Android à rapprocher des identifiants du
   `camcc` du noyau, et GDSC `titan_top`, `bps`, `ipe_0` correspondants.

## Sources disponibles

- **RFC Linaro (3 juil. 2026)** : incomplète. Le patch 3 n'ajoute que `camss-icp.c`,
  `camss-icp.h` et `camss-icp-hfi.h`. Il manque `camss-icp-hfi.c` (files de messages,
  `SYS_INIT`, lecture des messages), `camss-bps-cmd.[ch]`, `camss-bps-iq.h` et
  `camss-icp-hfi-frame.h`. Le pilote ne peut donc pas être compilé tel quel.
- **Pilote Android de référence (GPL, fork Xiaomi du camera-kernel SM8450)** :
  `github.com/xiaomi-sm8450-kernel/android_vendor_qcom_opensource_camera-kernel`,
  branche `zeus-s-oss` : `drivers/cam_icp/hfi.c` (958 lignes), `icp_hw/lx7_hw/`,
  `fw_inc/hfi_intf.h`. C'est la base pour écrire `camss-icp-hfi.c`.
- Le dépôt `MiCode/Xiaomi_Kernel_OpenSource`, branche `diting-s-oss`, ne contient que des
  device trees et des bindings, pas le pilote caméra.

## Prochaines étapes

1. Écrire `camss-icp-hfi.c` à partir du `hfi.c` Android et de `camss-icp-hfi.h` de la RFC.
2. Écrire les nœuds `icp`, `bps`, `ipe` dans le DTS du diting (désactivés par défaut).
3. Reprendre la RFC sur le noyau du dépôt, avec les valeurs du diting, et tenter un
   démarrage de l'ICP (échange HFI) sans traiter d'image.
4. Seulement après : traitement d'une trame par le BPS, puis intégration libcamera.

Les fichiers du firmware (`CAMERA_ICP.*`) sont propriétaires : ils ne sont pas dans le dépôt.

## État du portage

**16 nov. 2026 : l'ICP démarre sur le diting.** Le firmware `CICP.FW.5.0.0006` répond à la
demande d'initialisation, puis à `SYS_INIT` et au ping (`HFI ready, fw version 0x01000100`,
version d'API `0x23200ba`). Aucune image n'est encore traitée : il n'y a ni BPS ni IPE.

- `0934` : pilote ICP de la RFC complété par `camss-icp-hfi.c` (écrit à partir du `hfi.c`
  Android) et cas `qcom,sm8475-camss-icp`. Option `VIDEO_QCOM_CAMSS_HARD_ISP`, module
  `qcom-camss-icp`. Le paramètre `icp_stage=1..5` arrête le démarrage à une étape donnée.
- `0935` : nœud `icp@ac01000` dans `sm8475.dtsi`, désactivé par défaut ; `0939` l'active dans
  le DTS du diting (`linux-diting` 7.4-8 et suivants).
- `extra/camss-icp/` : compiler le module seul, et `faire-overlay.py` pour ajouter le nœud
  au `.dtb` en cours sans recompiler le noyau (inutile depuis `0939`).

Ce qui était faux dans la première version et faisait redémarrer le téléphone à la demande
d'initialisation (les deux points ont été corrigés ensemble, on ne sait pas lequel suffit) :

- **Registres CIRQ** : sur sm8450, état à `0x0c`, acquittement à `0x04` puis commande à
  `0x10`, ICP2HOST sur le bit 2 et chien de garde sur le bit 4 (`lx7_reg.h` Android). La RFC
  x1e80100 utilise `0x04`/`0x08` et les bits 0 et 6. Les interruptions restent masquées
  jusqu'à la réponse du firmware.
- **Flux SMMU** : les 14 flux du contexte « icp » du device tree Android
  (`0x2000 0x420`, `0x2040 0x420`, `0x2100 0x420`, `0x2080 0x400`) et `dma-coherent`.

Confirmé par l'essai : `pas_id` 33, zone `camera_mem@9f500000`, horloges et domaines du
sm8450, adresses HFI sous 256 Mo.

Le firmware doit être copié depuis la sauvegarde Android (`CAMERA_ICP.*`, y compris
le `.mdt`) dans `/usr/lib/firmware/qcom/sm8475/xiaomi/diting/`.

**Sessions BPS et IPE.** Avec `icp_selftest=1`, le module ouvre puis ferme une session
BPS et une session IPE dans le firmware : les quatre opérations réussissent. La structure
`hfi_cmd_async` de la RFC avait un champ `fw_handle` en trop après l'opcode (absent du
`hfi_cmd_ipebps_async` Android), d'où l'échec de destruction signalé dans la RFC.

**Après un démarrage à froid, réveiller la caméra avant de charger le module.** Le firmware démarre
(`HFI ready`) mais la première commande, `create handle`, expire (`-110`) tant que le sous-système
caméra n'a pas été alimenté. Une capture avec `cam` suffit : `cam -c 1 -s role=viewfinder -s
role=raw,width=1920,height=1080 --capture=5 --file=/tmp/reveil-#.raw`, puis `insmod`. Constaté le
25 nov. 2026 : sans elle, deux essais ont échoué, et le `rmmod` fait sur un firmware muet a
bloqué le téléphone (redémarrage forcé). Ne jamais faire `rmmod` après un `create handle: -110` :
redémarrer.

**Redémarrage sans reboot.** `rmmod` puis `insmod` fonctionne : les registres de handshake
(GP1 à GP3) sont remis à zéro avant chaque démarrage, sinon le firmware retrouve
l'ancienne demande d'initialisation et ne répond plus.

**Configuration des entrées et sorties (`CONFIG_IO`).** Acceptée par le firmware pour le
BPS (Bayer 10 bits vers NV12, 1920×1080) et pour l'IPE (NV12 vers NV12). Les structures de
l'en-tête du noyau Android sont périmées pour ce firmware : la description d'image fait
96 octets (60 côté Android), `BpsConfigIoData` a 12 images (1240 octets) et
`IpeConfigIoData` 62 images (8336 octets).

**Le firmware décrit ses propres structures.** `CAMERA_ICP.elf` contient ses tables de
débogage (DWARF). `tools/camera/dwarf_struct.py <elf> <Structure>` et
`tools/camera/dwarf_enum.py <elf> <ÉNUMÉRATEUR>` en affichent la disposition exacte, par
exemple `_BpsFrameProcessData` ou `_IpeConfigIoData`. Ses messages d'erreur sortent dans
`dmesg` (lignes `ICP:`). Le firmware n'est pas dans le dépôt.

**Traitement d'une image (`FRAME_PROCESS`) : le point d'arrêt actuel.** Avec
`icp_selftest_frame=1`, le module envoie au BPS une image Bayer synthétique. Le firmware
lit la commande et répond : `Striping Output from host is empty while SL is absent in FW`.
Ce firmware ne contient donc pas la bibliothèque de découpage en bandes du BPS : c'est à
l'hôte de fournir `BpsStripingLibOutMultiFrame` (4 736 octets, plus 832 octets par bande).
Sous Android, ce bloc est calculé par la bibliothèque propriétaire de CamX.

Ce qu'une image demande au BPS, d'après le DWARF du firmware :

| Bloc | Structure | Taille | État |
|---|---|---|---|
| Données de trame | `BpsFrameProcessData` | 4 932 | écrit, accepté jusqu'au découpage |
| Tampon CDM | (travail du firmware) | 512 Kio | alloué, taille donnée par `CONFIG_IO` |
| Réglages d'image | `BpsIQSettings` | 1 276 | forme connue, contenu à zéro pour l'instant |
| Programmes de registres | `CDMProgramArray` | 32 + 24 par programme | forme connue, liste vide |
| Découpage en bandes | `BpsStripingLibOutMultiFrame` | 4 736 + 832 par bande | **manquant** |

**16 nov. 2026 : le BPS écrit dans l'image de sortie.** Avec le découpage calculé à la main
(une passe, une bande sur toute l'image), le firmware programme la lecture, les recadrages
et les moteurs d'écriture, et le matériel écrit 464 000 octets dans le tampon de sortie
avant de s'arrêter sur une violation matérielle (`SCHED: Violation occurred`, code
`0xa0009`). L'image n'est donc pas encore traitée jusqu'au bout, et son contenu est à zéro :
les réglages d'image (`BpsIQSettings`) sont presque tous à zéro.

Ce qu'on sait du bloc de découpage `BpsStripingLibOutMultiFrame`, lu dans le firmware :

- les plages de lignes (passe) et de pixels (bande) sont des paires (première, dernière) :
  paire 0 pour l'entrée, paire n + 1 pour la sortie de passe n (`BpsPassOutputType`). La
  sortie pleine résolution (`BPS_OUTPUT_FULL_DS_4` = 1) est donc la paire 2 ;
- `stripesArrayOffset` se compte depuis le début de la passe ;
- les recadrages (`cropPass`, `cropStripe`) doivent être activés : le firmware divise
  lui-même la largeur par deux pour la chrominance ;
- activer un module dans `BpsIQSettings` (champ `EN`) se retrouve dans son registre ;
- le tampon CDM est rangé à positions fixes : trame à 0, modules de la passe à 1 000,
  lecture et écriture de la passe à 8 000, bandes à 10 000. Après une erreur, le firmware
  le remplace par un rapport de diagnostic (étiquettes `0x1234xxxx`).

Outils : `tools/camera/cdm-decode.py` (commandes de registres), `dwarf_funcs.py` et
`dwarf_params.py` (fonctions et paramètres du firmware), `xtensa-dis.py` (désassemblage
partiel : les instructions larges FLIX de 8 octets ne sont pas décodées).

**23 nov. 2026 : première image traitée de bout en bout par le BPS.** En 960 × 480, avec le
dématriçage coupé (`icp_selftest_w=960 icp_selftest_h=480
icp_selftest_iq_patch=664,1,780,255,788,255`), le firmware répond `0x0` et les deux plans NV12
sont écrits en entier (luminance 480 lignes, chrominance 240). Le contenu n'a pas encore de sens
(réglages d'image presque tous à zéro), mais toute la chaîne fonctionne.

Ce qui a mené là :

- **Moteurs d'écriture.** Avec `icp_fw_dump=0`, le firmware n'écrase plus le tampon CDM par son
  rapport, et `cdm-decode.py` montre le programme de registres réel. Client 0 (luminance) à
  `0x1000`, client 1 (chrominance) à `0x1100` : `+0x04` adresse, `+0x0c` largeur | hauteur << 16,
  `+0x14` pas de ligne, `+0x18` empaquetage. Leur hauteur vient de la paire de lignes de sortie
  de la passe ; la première ligne de la paire est ignorée.
- **`WrStatus`** (décodage du pilote Android de l'IFE, même famille de bus) : bit 31 violation de
  taille d'image, bit 28 violation de contrainte (hauteur impaire en NV12), bit 0 probablement le
  client 0. `0x101` en fin de travail réussi.
- **Recadrages.** Sur les 16 recadrages du découpage, trois sont programmés : n° 1 → `0x5860`
  (sortie DS4 probable), n° 4 → `0x6060` (sortie pleine, luminance), n° 5 → `0x6260` (sortie
  pleine, chrominance, largeur divisée par deux par le firmware). Les autres seuls donnent un
  délai dépassé (`0xa0007`). Le second champ de ces modules (lignes) reprend la plage de pixels
  de la passe, pas sa plage de lignes.
- **Largeur maximale d'une bande : environ 1 000 pixels.** À 1 088 pixels et plus, la luminance se
  bloque dès la 2e ligne ; à 1 024, délai dépassé ; à 960, elle passe. Une image de 1 920 pixels
  demande donc au moins deux bandes.
- **Le dématriçage cause la violation restante.** Activé, la luminance signale une violation de
  taille quelle que soit la hauteur annoncée (476 à 480). Coupé, le travail aboutit. Hypothèse :
  il lui faut des marges aux bords de la bande (pixels et lignes en plus à l'entrée, retirés par
  les recadrages), que CamX calcule dans son découpage et que le nôtre ne prévoit pas.

**Dématriçage : ce qui est mesuré (23 nov., 960 × 480).** Avec le dématriçage, la luminance
reçoit 4 lignes de moins que l'entrée lue, et la chrominance la moitié de l'entrée. Avec
l'entrée lue sur 484 lignes (paire 0 de la passe), la sortie sur 480 et la chrominance recadrée
sur ses lignes 1 à 240 (champ `firstOut/lastOut` du recadrage n° 5 de la passe, que le firmware
écrit dans `0x6268`), les deux plans ont la bonne taille, mais la violation reste. Elle reste
aussi avec une marge de 4 pixels en largeur, et sans le recadrage du DS4. La sortie en cause
n'est donc pas identifiée. Registres utiles : `0xa54` position de la bande (0 = bande unique,
1 = voisine à droite, 2 = voisine à gauche, 3 = les deux), `0xa5c` largeur lue en octets,
`0xa60` hauteur lue, `0x4960` activation du dématriçage.

**23 nov. 2026, soir : image traitée avec dématriçage, en 3 bandes.** En 960 × 480, avec le
découpage calculé par la bibliothèque de CamX (`sl-960x480.bin`, 3 bandes de 200, 332 et 444
pixels lus), le dématriçage et la conversion YUV actifs, le firmware répond `0x0`,
`WrStatus 0x101`, et les deux plans NV12 sont écrits en entier.

**23 nov. 2026 : pleine résolution.** En 1920 × 1080, 5 bandes (`sl-1920x1080.bin`),
dématriçage actif : `0x0`, `WrStatus 0x101`, luminance 1 080 lignes et chrominance 540 lignes
écrites en entier (3 110 400 octets). Commande :
`icp_selftest_w=1920 icp_selftest_h=1080 icp_selftest_sl_file=sl-1920x1080.bin
icp_selftest_iq_patch=492,1,664,1,780,255,788,255`.

**Lecture de l'image produite.** Après l'autotest, la sortie NV12 (sans lignes de réserve) est
dans `/sys/kernel/debug/qcom-camss-icp/bps-out.nv12` ; `ffmpeg -f rawvideo -pix_fmt nv12 -s
1920x1080 -i bps-out.nv12 bps-out.png` la convertit. Avec le dégradé d'entrée, le dématriçage
et sans conversion YUV (`icp_selftest_iq_patch=492,1,780,255,788,255`), la luminance reproduit
exactement le dégradé (0, 32, 64… 224 tous les 240 pixels), sans cassure entre les 5 bandes.
Avec la conversion YUV activée, tout vaut 0 : ses coefficients ne sont pas dans
`BpsIQSettings` mais dans les registres du module, que CamX programme par `CDMProgramArray`
(liste vide chez nous). Une entrée réelle se charge avec `icp_selftest_in_file=` (Bayer
10 bits dans des mots de 16 bits, depuis `/lib/firmware`).

**23 nov. 2026 : première vraie photo traitée par le BPS.** Image brute du HP1 capturée avec
`cam -c 1 -s role=viewfinder -s role=raw,width=1920,height=1080 --capture=30
--file=hp1-#.raw` (avec un flux brut seul, l'image est entièrement à zéro : l'exposition
automatique ne tourne pas ; avec l'aperçu, le capteur passe en 4096 × 3072, SGBRG10_CSI2P),
centre 1920 × 1080 extrait par `tools/camera/raw10-to-bps.py image.raw 1920 1080 hp1.bin 4096
3072`, chargé avec `icp_selftest_in_file=hp1.bin`, ordre Bayer GB (`icp_selftest_patch=12,3
icp_selftest_frame_patch=3684,3`). La luminance montre la scène, sans cassure entre les bandes ;
elle est sombre et plate (ni gamma, ni balance des blancs, ni conversion YUV programmés).

**23 nov. 2026 : première photo en couleur.** Les coefficients des modules ne sont pas dans
`BpsIQSettings` (qui ne porte que leurs interrupteurs) : CamX les écrit par un programme de
registres. `icp_selftest_regs=adresse,valeur,…` joint à l'image un programme `REG_RANDOM` de
type 72 (`PROGRAM_TYPE_GENERIC`, longueur codée « octets − 1 ») ; le firmware l'exécute.

Les registres viennent de `camera.qcom.so` (sauvegarde HyperOS, `vendor/lib64/hw`, pas dans le
dépôt) : sa section `.gnu_debugdata` (xz) contient la table des fonctions, dont les classes
`BPS…Titan680` ; `CreateCmdList` donne l'adresse et le nombre de registres,
`PackIQRegisterSetting` leur format, `Initialize` les valeurs par défaut, et les fonctions
`…Setting::CalculateHWSetting` l'échelle.

| Module | Interrupteur (`BpsIQSettings`) | Registres | Format |
|---|---|---|---|
| Conversion YUV (CST 1.2) | octet 664 | `0x5468`, 18 | par canal (Y, Cb, Cr), 6 registres : coeff. 0 et 1 (bits 0-12 et 16-28), coeff. 2 (bits 0-12), décalage ajouté (bits 19-31), 0, borne min (bits 20-31), borne max (bits 20-31). Coefficients signés 13 bits, 1,0 = 1 024, entrées dans l'ordre G, B, R. Domaine 12 bits : décalage de chrominance 2 048 pour 128 en sortie 8 bits. |
| Balance des blancs (WB 2.0.1) | octet 988 | `0x3868`, 12 | gains G, B, R aux registres 0 à 2, bits 17-31, 1,0 = 1 024 ; le reste à 0 |
| Matrice de couleurs (CC 1.3.1) | octet 652 | `0x4b68`, 10 | coefficients 12 bits signés, échelle 2^(7+q) (q aux bits 0-1 du registre 9), décalages bits 19-31 aux registres 6 à 8 |

Valeurs CST utilisées (BT.601 de CamX, décalages 2 048) :
`0x5468,0x750259,0x546c,0x132,0x5470,0x0,0x5474,0x0,0x5478,0x0,0x547c,0xfff00000,0x5480,0x1fe1eae,0x5484,0x1f54,0x5488,0x40000000,0x548c,0x0,0x5490,0x0,0x5494,0xfff00000,0x5498,0x1fad1e55,0x549c,0x1fe,0x54a0,0x40000000,0x54a4,0x0,0x54a8,0x0,0x54ac,0xfff00000`.
Avec la balance des blancs calculée en « monde gris » sur l'image (B × 1,38, R × 1,43),
la photo du HP1 sort avec des couleurs neutres (U et V moyens à 128), encore sombre : il
manque le gamma (module GLUT, table chargée par un programme DMI) et la matrice de couleurs.

**Gamma (GLUT, `BPSGamma151Titan680`).** Interrupteur à l'octet 660 de `BpsIQSettings`. Trois
tables de 256 entrées de 32 bits (1 Ko), chargées par trois commandes CDM DMI (mot 0 : `1 << 24
| (0x400 − 1)`, mot 1 : adresse de la table, mot 2 : `sélecteur (1, 2, 3) << 24 | 0x5208`),
dans un programme de type 7 (`BPS_GLUT_LUT_PROGRAM`). Entrée : valeur 12 bits (bits 0-11) et
écart signé avec l'entrée suivante (bits 12-23). `tools/camera/bps-gamma.py sortie.bin 2.2 1.0
64` écrit les tables (gamma 2,2, noir à 64 sur 10 bits retiré dans la table) ; chargement par
`icp_selftest_glut_file=`. Avec le gamma, la luminance moyenne de la photo passe de ~40 à 109 ;
avec le noir mesuré (67), les noirs redeviennent noirs. Le module de soustraction du noir
(`BPSBLS121Titan680`, 6 registres à `0x3e68`, interrupteur à l'octet 1060) : format décodé le
25 nov. 2026 (`tools/camera/bps-bls.py`) : niveau de noir à `0x3e68` (champ de 18 bits, bits
14-31), gain Q11 `2^N / (2^N - noir)` à `0x3e6c`, quatre seuils par canal à `0x3e70-0x3e7c`
(plafond `2^N - 1`). Vérifié sur le téléphone le 25 nov. 2026 : le décalage se donne à l'échelle N = 17 (noir 67 sur
10 bits -> 8 576 ; à N = 14 il est sans effet, à N = 18 deux fois trop fort). Les quatre « Threshold
config » sont des seuils de noir par canal, même échelle : sous le seuil, le canal est forcé à 0
(0x3e70 Gr, 0x3e74 Gb, 0x3e78 B, 0x3e7c R). Niveau de noir à retenir : **54** (sur 10 bits, `bps-bls.py 54`) : 0,0 % de pixels sombres colorés ;
58 en laisse 0,001 %, 62 0,062 % (taches rouges visibles). Seuils à laisser à 0x4000, sans effet : relever le seuil d'un canal (rouge 0x4a00 : taches rouges
remplacées par de grandes plaques turquoise) ou des quatre (0x4400 : 1,3 % de pixels sombres colorés,
0x4c00 : 7 %) ajoute du bruit coloré dans les ombres, parce que la coupure agit sur les échantillons
bruts avant le dématriçage. Mesure : part de pixels `Y < 70` avec `|U-128| > 25` ou `|V-128| > 25`.

**Matrice de couleurs.** `tools/camera/bps-ccm.py c0 … c8 [q]` convertit une matrice RVB 3x3
en registres CC 1.3.1 (interrupteur à l'octet 652). Les matrices du HP1 sont dans
`com.qti.tuned.diting_semco_s5khp1_wide.bin` (sauvegarde HyperOS, `vendor/lib64/camera`, pas
dans le dépôt) : une trentaine de matrices (selon la température de couleur et la luminosité),
repérables comme 9 flottants dont chaque ligne fait 1. Le découpage ne change pas avec elle.
Vérifié le 23 nov. 2026 : la matrice identité redonne l'image sans matrice, et la matrice
`1.74 -0.5794 -0.1605 -0.2432 1.4669 -0.2237 -0.0624 -0.7943 1.8567` du HP1 donne des couleurs
plus saturées, sans permutation. Chaîne complète utilisée : `icp_selftest_iq_patch=492,1,652,1,
660,1,664,1,780,255,788,255,988,1`, `icp_selftest_regs=` CST + WB + CC (40 écritures, limite
128), `icp_selftest_glut_file=` tables gamma avec noir à 67.

**Balance des blancs et noir : vérifications du 23 nov. 2026.** Ordre des gains G, B, R
confirmé : gains calculés sur le mur gris de la photo, il ressort neutre (U = V = 128) ; dans
l'ordre G, R, B, il vire (V = 118). Le module de balance des blancs multiplie les valeurs brutes,
noir compris : les gains doivent être calculés sur les valeurs avec le noir tant que le noir
n'est retiré qu'ensuite (dans la table gamma). Calculés sans le noir, ils laissent une dominante
(magenta ou cyan selon l'ordre). Le vrai remède sera le module de soustraction du noir, avant la
balance des blancs. La méthode « monde gris » se trompe sur une scène dominée par une couleur
(tissu orange rendu rose). Matrice de couleurs : le rangement des lignes est vérifié (ajouter
0,3 V à la sortie R donne au mur gris une teinte rouge, U 125, V 137) ; la matrice
`1.74 -0.5794 …` sature trop et tire l'orange vers le rose sous cet éclairage : CamX choisit et
interpole la matrice selon la température de couleur, ce qui reste à faire. Avec la matrice
identité, les couleurs sont proches de la réalité.

**Le découpage dépend des modules activés** : activer la balance des blancs change les marges
des bandes ; avec un découpage calculé sans elle, violation de taille. Recalculer le découpage
avec les mêmes `--iq` que l'image (`bps-striping.py … --iq 492,1,664,1,780,255,788,255,988,1`).

**Bibliothèque de découpage de CamX.** `tools/camera/bps-striping.py LIB.so LARGEUR HAUTEUR`
exécute `libipebpsstriping.so` (sauvegarde HyperOS, `vendor/lib64`, pas dans le dépôt) dans un
émulateur Unicorn : elle n'importe que la libc. Appels : `BPSStripingLibraryContextCreate(configIo,
memOp, titanVersion = 0x60800, hwVersion, &handle, &taille, &tailleCdm)` puis
`BPSStripingLibraryExecute(handle, {iq, cadl, cœurs, reConfigIo}, sortie, métadonnées,
userBPSArgs)`. Sa bande fait 848 octets ; le DWARF du firmware en décrit 832, mais le firmware lit bien
les bandes de 848 octets (avec 832, seule la première bande est lue correctement et la
lecture comme l'écriture sont coupées). Le fichier produit va dans `/lib/firmware` et se charge avec
`icp_selftest_sl_file=`. Ce qu'elle montre : 448 pixels de sortie au plus par bande (3 bandes
pour 960, 5 pour 1 920, rangées de droite à gauche), 4 pixels de marge par côté pour le
dématriçage, plages de lignes de la passe égales à l'image, recadrages de la passe en lignes
(chrominance : 0 à H/2 − 1).

**27 nov. 2026 : le vert était une copie du bleu (récupération de canal).** Avec la matrice du
fichier de réglage, l'orange virait au rose. Mesures sur la photo de test : l'image brute est bien
GBRG avec quatre positions distinctes (`tools/camera/raw10-phases.py`), mais en sortie du BPS le vert
était identique au bleu, pixel pour pixel, et le gain « bleu » de la balance des blancs faisait bouger
les deux. Cause, lue dans `BPSWB201Titan680::UpdateFirmwareData` (CamX) et le DWARF du firmware : la
balance des blancs 2.0 a une **récupération de canal** (reconstruction des canaux saturés) réglée par
`BpsIQSettings` octet 992 (`WbParameters.channelRecovery`) et 996 (`recoveryInterpRange`), que le
firmware programme lui-même à partir de `0x3860`. CamX y met 3 (coupée) en usage normal ; à 0 elle
est active avec des seuils nuls et remplace le vert. **Toujours passer `--iq 992,3`.** Écrire le
registre `0x3894` ne sert à rien (le firmware écrit par-dessus). Les registres du dématriçage
(`0x4968`-`0x4974`) et ses interrupteurs (octets 492-512 : `EN`, `COSITED_RGB_EN`, `DIR_G_INTERP_DIS`,
`DIR_RB_INTERP_DIS`, `DYN_G_CLAMP_EN`, `DYN_RB_CLAMP_EN`) n'y étaient pour rien. Une fois le vert
réel, les seuils du BLS à `0x4000` mettaient le vert des ombres à 0 (taches violettes) : seuils à 0
par défaut dans `bps-bls.py`. Ensuite, ombres magenta : le BLS agit **après** la balance des blancs, donc le noir multiplié
par les gains laissait un excès de rouge et de bleu. Les registres 3 à 8 de la balance des blancs
(`0x3874`-`0x3888`, champ de 18 bits aux bits 14-31, même valeur partout dans CamX) sont un noir
préservé : sortie = (entrée − noir) × gain + noir, échelle noir10 × 256 (`--wb-noir 54` dans
`bps-params.py`). Avec lui, les gains se calculent sur l'image brute sans le noir (1,71 et 1,91
pour la photo de test) et mur comme ombres sont neutres. Le noir lui-même a été mesuré sur une
image noire (objectif masqué) : **64** sur les quatre positions ; avec 54, les ombres gardaient un
reste magenta. Valeurs retenues : `--wb 1,1.80,2.04 --wb-noir 64` et `bps-bls.py 64`. Matrice selon l'éclairage :
`tools/camera/chromatix-cc13.py`.

**23 nov. 2026 : pilote V4L2 du BPS.** Le BPS est un périphérique mémoire à mémoire
(`camss-bps.c`, dans le module `qcom-camss-icp`) : RAW10 compacté en entrée, NV12 en sortie,
réglages d'image et découpage passés en un bloc (`tools/camera/bps-params.py`). La photo du HP1
sort par `/dev/video18` identique à celle de l'autotest, en ~4 ms. Architecture, format du bloc
et commandes d'essai : [isp-pilote.md](isp-pilote.md).

Reste à faire : découpage en pleine taille (4096 × 3072), gestionnaire libcamera `diting` et
son IPA (balance des blancs, exposition, choix de la matrice de couleurs, noir), module de
soustraction du noir (BLS), puis l'IPE et le JPEG.

## EEPROM de calibration du module HP1

Puya P24C128F (16 Ko) à l'adresse 0x51 du bus CCI du HP1 (`i2c-3`), déjà déclarée dans le DTS
et gérée par `at24` : `sudo cat /sys/bus/i2c/devices/3-0051/eeprom > ~/hp1-eeprom.bin`
(le capteur doit être alimenté : `echo on > /sys/bus/i2c/devices/3-0010/power/control`).
Décodage : `tools/camera/hp1-eeprom.py`. Le fichier brut reste hors du dépôt (numéro de série).

- Blocs « 00 id 01 … somme », somme = octets depuis 01 jusqu'avant la somme, modulo 255.
- Bloc 03 (0x60) : ombrage 17 × 13, R Gr Gb B en 16 bits gros-boutiste dès 0x67, centre
  normalisé à 1023. Chute aux coins : gain de correction ≈ 5,5 à 6,5 (R chute le plus vite).
- Bloc 04 (0x770) : balance des blancs, moyennes R Gr Gb B du module puis de la référence.
  Avec le noir 64 : gains du module R 1,62, B 1,80 (le gain B de 1,80 réglé à la main était juste).
- Bloc 07 (0xf30) : cartes de gain PDAF gauche et droite 17 × 13 (minimum décalé à droite
  pour la gauche et inversement), précédées des dimensions.
- Blocs 09 « PD01 » et 0b « PDXT » : données PDAF (défocalisation, diaphonie), à décoder.
- Bloc 02 (0x45) : 0x02a0, 0x025e, 0x03ff, peut-être les codes de mise au point du VCM.
- 0x59 répond aussi sur ce bus sans pilote : à identifier (OIS ?).

## Ombrage de l'objectif (LSC 4.1.1, `BPSLSC411Titan680`)

Relevé le 27 nov. 2026 dans `camera.qcom.so` (`CreateCmdList`, `PackIQRegisterSetting`,
`UpdateFirmwareData`, noms des champs dans les journaux de `LSC411CalculateSetting`) et dans le
DWARF du firmware (`LensRollOffParameters_480`, `_ProgramType`).

- **Tables** : 3 DMI de 884 octets (17 × 13 mots de 32 bits, ligne par ligne) au registre
  `0x3608`, sélecteurs 1, 2, 3, programme de type 5 (`BPS_LENS_ROLLOFF_LUT_PROGRAM`).
  Table 1 : R | Gr << 14 ; table 2 : B | Gb << 14 ; table 3 : ALSC (gain moyen 12 bits |
  moyenne 18 bits << 12), inutile sans ALSC. Gains sur 14 bits, 1,0 = 1 024.
- **Registres** (13 à `0x3668`) : 0 : gains horizontaux − 2 (bits 0-3), verticaux − 2 (4-7) ;
  1 : largeur de bloc − 1 (0-10), hauteur − 1 (16-25) ; 2 : largeur de sous-bloc − 1 (0-10),
  `x_delta` (12-28) ; 3 : hauteur de sous-bloc − 1 (0-9), `y_delta` (12-28) ; 4 : `Bx_d1`, `By_e1`
  (départ dans le sous-bloc) ; 5 : décalage ajouté (bits 14-31) ; 6 : `By_init_e1` (0-19) ;
  7, 8, 12 : pondération de luminance (ALSC) ; 9, 10 : recadrage ; 11 : décalage retranché
  (bits 14-31). Profondeur du module : 18 bits (noir 10 bits × 256).
- **`BpsIQSettings`, octets 444 à 488** : `EN`, `ALSC_EN`, `NUM_SUBBLOCKS` (facteur
  d'interpolation, 2^n sous-blocs par bloc), largeur de sous-bloc − 1, largeur de bloc − 1,
  bloc, sous-bloc et pixel de départ, gains horizontaux − 2, puis départs verticaux.
- Tout est dans le domaine Bayer (demi-largeur). La bibliothèque de découpage le confirme :
  position = x/2 + départs, bloc = position / largeur de bloc, sous-bloc et pixel ensuite. Le
  découpage doit être recalculé avec ces octets de `BpsIQSettings` (bandes calées sur les blocs).
- `tools/camera/bps-lsc.py` fait tout depuis l'EEPROM : en 4096 × 3072, blocs de 128 × 128,
  8 sous-blocs de 16, `x_delta` = 2^20 / 16 (hypothèse : pas de 2^20, à vérifier sur image).
- Pilote : section `lsc` du bloc de paramètres (version 2 ; la version 1 reste acceptée).

**27 nov. 2026 : essai sur le téléphone.** Même image brute 4096 × 3072 passée deux fois dans le
BPS (`v4l2-ctl`), avec et sans la section `lsc` : aucune cassure aux 10 frontières de bandes (rapport
identique à 0,005 près de part et d'autre), correction lisse, minimale au centre, qui monte vers les
bords (≈ × 2 en linéaire à gauche, moins à droite, scène en partie saturée de ce côté) ; teinte
stable (R/V et B/V à ± 5 %). Le pas de 2^20 pour `x_delta` est donc plausible. Reste une mesure sur
image uniforme (papier contre l'objectif) pour régler la force et vérifier la symétrie.
Piège : `v4l2-ctl --stream-to` écrit le tampon entier (image + 64 Ko) ; couper avec
`head -c 18874368` avant `ffmpeg`.

**27 nov. 2026 : image uniforme (papier contre l'objectif, même brut passé deux fois).** Luminosité
linéaire des coins rapportée au centre : 0,27 à 0,31 sans correction, 0,74 à 0,87 avec (force 0,85,
résidu attendu ≈ 0,8). Teinte des coins (R/V rapporté au centre) : 0,74 sans, 0,92 à 0,96 avec ;
B/V : 0,94 → 1,01. Le format est donc validé (`x_delta` au pas de 2^20, ordre des canaux, table
de l'EEPROM étalée sur tout le champ). Le côté droit reste un peu plus sombre, comme sans
correction : éclairage du papier venu de la fenêtre. Fichier en service :
`/lib/firmware/bps-params-4096x3072.bin` avec la section `lsc` ; reste à faire le 1920 × 1080
(découpage propre) et, plus tard, des tables selon l'éclairage comme CamX.

## Pixels défectueux et pixels de phase (BPSBPCPDPC311Titan680)

Format relevé dans `camera.qcom.so` : table de 512 octets (positions des pixels de phase) en DMI
à `0x3008`, sélecteur 1 ; registres `0x3068` (noir), `0x3070` (seuil BPC), `0x3078`-`0x308c`
(gains R/G, B/G, G/R, G/B propres aux pixels de phase, début et fin de la zone du motif),
`0x30b4`-`0x30b8` et `0x30d4`-`0x30d8` (décalages de tuile, rapport de seuil). Les pixels chauds
isolés sont aussi traités par `BPSBPCABF411` (avec le débruitage).

Mesure du 27 nov. 2026 (`tools/camera/raw-defauts.py`) sur des images brutes 4096 × 3072 : image
uniforme, 4 pixels hors seuil sur 12,6 millions, aucun motif régulier ; image noire (doigt sur
l'objectif, gain au plus haut), aucun pixel chaud. En mode regroupé 4 × 4, le HP1 corrige
lui-même pixels de phase et défauts : module PDPC inutile en 12 Mpx. À reprendre pour les
modes 50 et 200 Mpx (remosaïquage).

## Débruitage (BPC-ABF 4.1.1, `BPSBPCABF411Titan680`)

Le calcul de CamX est bien dans `camera.qcom.so`, mais appelé par une table de fonctions
(`0x13d3820`, remplie par relocations RELR : lire la valeur dans le fichier donne l'adresse) :
`BPCABF411Interpolation::RunInterpolation` (`0x10d3d98`) et
`BPCABF411Setting::CalculateHWSetting` (`0xd4b218`). Ce dernier n'appelle que `logf`, `llroundl`
et `__extenddftf2` : `tools/camera/camx-abf.py` l'exécute dans unicorn avec la région du
fichier de réglage interpolée selon le gain (déclencheurs : gain DRC, rapport HDR, gain total
du capteur 1 à 256 ; l'instance 65 a 27 régions).

- Région `bpcabf41_rgn_dataType` (428 octets) : sbpc_fmax, sbpc_fmin, sbpc_maxshft,
  sbpc_minshft, sbpc_offset, blk_pix_matching_rb, _g, noise_stdlut_level_tab[65],
  distance_ker_tab[6], curve_offset_tab[4], noise_prsv_anchor_lo, _hi, noise_prsv_lo_tab[2],
  _hi_tab[2], radial_gain_tab[10], edge_softness, hot/cold_pixel_correction_disable,
  same_channel_recovery, fmax, fmin, bpc_offset, bcc_offset, correction_threshold.
- Réserve du module (dans le nœud `bpcabf41_bps_v2`, u32 26 à 31) : cross_process_en puis 5
  ancres radiales (0 ; 0,4 ; 0,6 ; 0,8 ; 1).
- Entrée `BPCABF411InputData` lue : 0x14 ABF, 0x18 BPC, 0x1c BPC simple (activations), 0x24
  banque, 0x28 largeur et 0x2c hauteur (u16), 0x30 noir (16 bits : noir10 × 64), 0x34 et 0x38
  début de l'image (s16), 0x58 ordre Bayer, 0x60 version Titan (0x60800), 0xc0/0x15c gain de
  bruit facultatif, 0xcc décalage.
- Sortie déballée rangée en 23 registres : `0x3c68` BPC, `0x3c6c` ABF, `0x3c80`-`0x3c8c`
  détection et récupération BPC, `0x3ca0`-`0x3cbc` BPC simple, filtre, préservation du bruit,
  `0x3cc8`-`0x3ce8` réduction radiale (ancres, bases, pentes, décalages, centre, r²) ; table de
  bruit de 64 mots en DMI `0x3c08` sélecteur 1, programme 4 (`BPS_ABF_LUT_PROGRAM`).
- `BpsIQSettings` : 384 EN, 388 BPC_EN, 392 ABF_EN, 396 SINGLE_BPC_EN. Le découpage doit être
  recalculé avec 384,1,392,1 (recouvrement des bandes).
- Pilote : bloc de paramètres version 3 avec une section `luts` générique (programme, DMI,
  données) ; `tools/camera/bps-bloc.py` ajoute registres, octets et tables à un bloc existant.

**27 nov. 2026 : premier essai du débruitage.** Même image brute (pièce peu éclairée) passée avec et
sans le module (réglage Xiaomi du gain 16, instance 65) : aucune erreur, 4 programmes envoyés
(registres, gamma, ombrage, table ABF). Bruit haute fréquence mesuré sur zones unies : −6 à −14 %
(mur clair 3,29 → 3,07, sol 2,58 → 2,23), image par ailleurs identique (écart moyen 0,46 niveau).
Le réglage du BPS est volontairement léger : chez Qualcomm, le gros du débruitage se fait dans
l'IPE (ANR, filtrage temporel). Piège rencontré : stockage plein (images ARGB de 50 Mo de `cam` dans
`/tmp`) → fichiers de sortie tronqués sans message d'erreur clair.

**Débruitage automatique (libcamera, patch 0020, `libcamera-diting` 0.7.0-18).** `camx-abf.py
--gains /lib/firmware/bps-abf-4096x3072.bin` calcule 17 réglages (gains 1 à 256) ; libcamera les
charge si le bloc `bps-params-LxH.bin` (version 3) contient déjà les 23 registres ABF et la table
du programme 4, et y écrit le réglage le plus proche du gain du capteur (contrôle de gain
analogique / son minimum) à chaque changement ; balance des blancs et débruitage partent dans un
seul envoi du bloc par image. Essai de force (×4 sur le gain 16) : −20 % de bruit mais autant de
détail perdu ; on garde la force du réglage Xiaomi.

Vérifié le 27 nov. 2026 (HP1 12 Mpx, objectif couvert pendant la capture) : « BPS noise reduction:
17 settings, gains 1-256 », puis réglages 4, 8, 16, 32, 64 choisis au fil de la montée du gain
(130 → 2048), sans erreur du BPS. Rappel après un redémarrage : le numéro `cam` du HP1 change
(`N=$(cam -l | grep 'i2c-bus@1/camera@10' | cut -d: -f1)`) et le module se recharge à la main.

**1920 × 1080 (aperçu de plasma-camera).** Le mode 1080p du HP1 lit le recadrage 16:9
`0,1536,16384,9216` du capteur (pilote `s5khp1`, `.crop`) : `bps-lsc.py --champ
0,1536,16384,9216` place la table de l'EEPROM en conséquence (blocs 60 × 48, 4 sous-blocs de
15 × 12). Débruitage : `camx-abf.py --taille 1920x1080` (centre radial −960, −540). Découpage
`sl-1920x1080-lsc-abf.bin` (5 bandes) avec les octets de référence, ceux du LSC et 384,1,392,1.
Bloc : `bps-bloc.py --lsc` ajoute les tables d'ombrage à un bloc existant.

### Aperçu 1080p sombre : la trame, pas le capteur

Le mode 1080p du HP1 (`mode6` : 8 × 8 pixels regroupés, 120 i/s, classé « HFR » par CamX)
semblait ignorer la pose et le gain. Le module CamX (`sensormodule-champs.py`) ne contient
aucun réglage d'exposition propre à ce mode : mêmes registres, gain maximal 64×, effet après
2 images. La comparaison des tables (`camregs-diff.py`, adresses sur 32 bits avec la page
0xfcfc) montre que les modes 1080p à 120 et 240 i/s ne diffèrent que par la trame ; recopier
dans le 1080p les réglages internes du 12 Mpx (`camregs-patch.py`) n'a rien apporté, et la
copie complète des pages 0x2000-0x2002 empêche toute image.

La mesure de l'image brute a tranché : face à une lampe, le brut 1080p donne 105 (noir 63)
avec 8,3 ms et 64×, le brut 12 Mpx 138 avec 50 ms et 42× ; rapportée à la pose et au gain,
la sensibilité est la même. La limite venait de la trame à 120 i/s (pose ≤ 8 ms), que la
boucle d'exposition du BPS ne pouvait pas dépasser. Patch libcamera 0021 : avec
`LIBCAMERA_QCOM_BPS_MIN_FPS=N`, la boucle allonge la trame (VBLANK) jusqu'à N i/s en basse
lumière (60 i/s par défaut, meilleur compromis jugé à l'usage ; 0 garde la cadence du mode ; à 120 i/s la pièce reste sombre même à
64×, le gain étant pourtant bien appliqué : 64× → 16× fait chuter la luminosité), la pose maximale suivant VBLANK
(hauteur + VBLANK − marge). Vérifié : pose jusqu'à 10 402 lignes (33 ms), 30 i/s en
intérieur, luminosité stable vers 90-100 avec un gain de 7 à 12×.

### Courbe de tons, saturation et balance des blancs (28 nov. 2026)

Image délavée : la table gamma des blocs était une puissance pure 1/2,2 (`bps-gamma.py 2.2`),
dont la pente presque verticale au noir change le bruit des ombres (gain, ombrage dans les coins)
en gris clair ; le noir lui-même était bien retiré (BLS 64, noir préservé de la balance des blancs
64). Réglage retenu : `bps-gamma.py G --srgb --coupe 2.5 --contraste 0.25` (sRGB avec partie
linéaire, 2,5/255 de noir écrasé, courbe en S à 25 %) et `bps-bloc.py … --gamma G --saturation 1.2`
(coefficients de chrominance de la CST × 1,2). Couleurs jugées proches de la réalité dehors et
dedans. La balance des blancs de libcamera linéarisait la sortie avec la puissance 2,2 et un noir
à 48 : avec la nouvelle courbe, elle oscillait (couleurs qui clignotent) et se posait sur un voile
jaune. Patch libcamera 0023 : elle inverse la table gamma du bloc, divise la chrominance par le
gain de la CST et avance par pas amortis (exposant 0,35, ±10 %) ; gains stables à ±1 %.

### Noir retiré à moitié (27 déc. 2026)

Voile gris sur les photos arrière : à pose et gain divisés par 64 (`tools/camera/noirs.cpp`), le noir sortait encore à
37 (HP1) et 55 (S5K4H7) au lieu de 0. Deux causes :

- le champ `0x3e68` du BLS est à l'échelle **N = 18** (noir10 × 256, comme le noir préservé de la balance des
  blancs) : la valeur 8192 (N = 17) ne retirait que 32 sur 64. Mesuré avec 8192, 12288, 14336, 16384 : noir à 37, 16,
  1, 0. La mesure du 25 nov. qui concluait à N = 17 est à oublier, et le « bruit des ombres » du 28 nov. était ce
  reste de noir ;
- les blocs du S5K4H7 avaient encore l'ancienne table gamma en puissance 1/2,2.

Correction sans refaire les blocs (à lancer pour chaque `bps-params-*.bin`, garder l'original) :

```sh
tools/camera/bps-gamma.py g.bin 2.2 --srgb --coupe 0 --contraste 0.25
tools/camera/bps-retouche.py ORIGINAL.bin NOUVEAU.bin --noir 64 --gamma g.bin --saturation 1.2
```

La boucle d'exposition de libcamera supposait un noir à 48 : patch 0034, noir à 0, et en contre-jour une moyenne d'au
moins 62 au lieu de s'arrêter dès que 2 % de l'image est blanche. Patch 0033 : `AeEnable` et `ExposureValue`
(exposition figée puis corrigée, pour les images sombres du HDR ; sert aussi au réglage d'exposition de plasma-camera).

### Zoom 2× et mise au point (27 déc. 2026)

- **Zoom dans le capteur** : le `mode10` du module lit la moitié centrale (4096, 3072, 8192 × 6144) en 2 × 2, soit
  4096 × 3072 à 30 i/s. Même taille que le 12 Mpx, donc choisi par le recadrage (patch noyau 0944). libcamera (0035)
  l'annonce par `ScalerCrop` (limite basse) si `/lib/firmware/bps-params-s5khp1-4096x3072-zoom.bin` existe, et
  l'application le demande par `CameraConfiguration::sensorConfig`. L'ombrage est celui du centre, le reste du bloc
  ne change pas :

```sh
sudo cat /sys/bus/i2c/devices/*-0051/eeprom > hp1-eeprom.bin
tools/camera/bps-lsc.py hp1-eeprom.bin 4096x3072 --champ 4096,3072,8192,6144 --table zoom.bin
tools/camera/bps-bloc.py /lib/firmware/bps-params-4096x3072.bin zoom-bloc.bin --lsc zoom.bin
sudo install -m644 zoom-bloc.bin /lib/firmware/bps-params-s5khp1-4096x3072-zoom.bin
```

  À mise au point égale, plus de détail qu'un recadrage du 12 Mpx (trame d'un tissu, petites inscriptions).
- **Mise au point avec le BPS** : `AfMode`, `LensPosition` (0 à 100), `AfMetering` et `AfWindows` (1/10000 de l'image),
  comme avec l'ISP logiciel : point tactile et réglette de plasma-camera. Vérifié : objectif à 138 en visant le fond, 373
  en visant un objet proche. Un réglage absent d'une requête garde sa valeur.

### Matrice de couleurs selon l'éclairage (28 nov. 2026)

`tools/camera/bps-ccm-table.py TUNED.bin bps-ccm.bin` précalcule les matrices CC 1.3 du fichier
de réglage (instance 929) sur une grille indice de luminosité (195 à 650 ; la région « plein
soleil » 1-145, bien plus saturée, est écartée car la CST ajoute déjà 1,2 de saturation) ×
température de couleur (2300 à 7500 K), avec le lieu des corps noirs (points de référence
D75, D65, D50, A, Horizon). Patch libcamera 0025 : température estimée à partir des gains de
balance des blancs (projection de log R/V, log B/V sur le lieu), indice de luminosité
100 + 78 × log10(pose × gain / 0,6 ms), matrice interpolée (mired pour la température) écrite
dans les registres 0x4b68-0x4b8c du bloc quand un coefficient change de plus de 0,02. Vérifié :
4100 à 4400 K et indice 320-350 dans une pièce éclairée par la fenêtre.

### Démarrage automatique (28 nov. 2026)

Plus de réveil ni de variable à la main :
- libcamera (patch 0026, `libcamera-diting` pkgrel 30) utilise le BPS dès que le convertisseur
  `qcom-camss-bps` est présent, et seulement pour les caméras qui ont un bloc
  `/lib/firmware/bps-params-LxH.bin` pour une de leurs tailles (HP1) ; frontale et macro
  gardent l'ISP logiciel (un seul flux par caméra tant que le BPS est chargé : pas de flux brut
  en plus). `LIBCAMERA_QCOM_BPS=0` coupe le BPS.
- `extra/camss-icp/camera-icp.service` : au démarrage, capture brute de 5 images du HP1 avec
  `cam` (réveil du sous-système caméra), puis `modprobe qcom-camss-icp`. Installation :
  `sudo install -Dm644 extra/camss-icp/camera-icp.service /etc/systemd/system/camera-icp.service`,
  `sudo systemctl enable camera-icp.service`.
- depuis `linux-diting` 7.4-8, le paquet fournit le module, active le nœud (`0939`) et bloque le
  chargement automatique (`/usr/lib/modprobe.d/linux-diting-icp.conf`) : rien à refaire après une mise
  à jour du noyau. Un ancien `qcom-camss-icp.ko` dans `extra/` ou `updates/` est à retirer.
- essayé sur la 7.4 le 23 déc. 2026 (nœud activé à la main) : 5 images brutes, `HFI ready`, BPS sur
  `/dev/video18`. Restent trois `i2c-qcom-cci … timeout` après la capture, cause inconnue.

### OIS de la caméra principale : recherche sur le bus caméra (28 nov. 2026)

**Conclusion corrigée le 28 déc. 2026 : l'OIS est piloté par le processeur de capteurs, voir la fin du document.**

Recherche complète, sans rien trouver à piloter :
- module CamX `diting_semco_s5khp1_wide` : section OIS (`diting_ois`) entièrement vide,
  alimentation comprise ;
- `camera.ko` d'Android (`vendor_dlkm`, ROM OS2.0.204.0) : pilote OIS générique de Qualcomm et
  mise à jour de firmware pour deux puces, SEM1217S (registres 16 bits d'adresse : `0x0000`
  commande, `0x0001` état, `0x0200`/`0x0201` autofocus, `0x1008` version sur 4 octets,
  `0x1000`-`0x1100` mise à jour) et RUMBAS4H, utilisées par d'autres téléphones Xiaomi ;
- `dtbo.img` (entrée 2, « Diting ») : aucun nœud OIS, contrairement à Mayfly, Unicorn, Thor,
  Zizhan… ; caméra principale alimentée par trois régulateurs seulement (dvdd 1,1 V GPIO 2,
  avdd 2,9 V GPIO 70, avdd2 1,86 V GPIO 97), actionneur sans alimentation propre ;
- bus I2C du HP1 : rien à l'adresse d'une puce OIS ; `0x59` renvoie `0xff` partout (sans doute
  la page d'identification de l'EEPROM P24C128F en `0x51`).
Vérifié aussi sur le téléphone : la broche 97 (`camera_wide_avdd2_ldo`, 1,86 V, `cam_v_custom1`
d'Android, jamais allumée sous Linux, le pilote s5khp1 prenant « vdda2 » sur le WL2866D) mise à 1
à la main ne fait apparaître aucune puce ; balayage des quatre bus CCI : seulement les capteurs,
l'autofocus 0x0c et l'EEPROM (0x59 n'apparaît que capteur alimenté : page d'identification de
l'EEPROM).
Le 12T Pro est pourtant annoncé avec OIS : stabilisation autonome dans le module (contrôleur et
gyroscope intégrés), démarrée à la mise sous tension, sans commande du téléphone. Rien à faire
sous Linux. Outil : `tools/dtbo-noeuds.py`.

### Autofocus par contraste (28 nov. 2026)

Patches libcamera 0022 et 0027 (`libcamera-diting` pkgrel 39). Mesure : différence seconde
absolue de la luminance (pas de 2 pixels) dans le tiers central, divisée par la somme de la
luminance. Une mesure quadratique sur la moitié centrale, essayée pour une horloge sur un mur
uni, échouait bien plus souvent : écartée. Recherche :
- départ de la position actuelle (première fois : 1/5 de la course), pas de 1/12 de la course
  (85 sur 0-1023), doubles tant qu'aucun pic ne se dessine ; vers l'infini d'abord si l'objectif
  est dans les deux tiers « proches », demi-tour si la première mesure est moins bonne ;
- arrêt deux pas après un pic net (ou un pas bien plus bas), objectif placé au sommet d'une
  gaussienne passant par le meilleur point et ses voisins (parabole sur les logarithmes), sans
  passe fine ;
- une image floue devient souvent un peu plus nette vers une butée sans y avoir de pic : arrivée
  à une butée, la recherche examine aussi l'autre côté, et un vrai pic l'emporte sur une valeur
  de bout de course moins de 25 % plus haute ;
- 3 images d'attente après chaque déplacement (`LIBCAMERA_QCOM_BPS_AF_SETTLE` ; à 2, quelques
  recherches sans pic), deux images par position au-delà d'un gain de 16×.
Surveillance : une mesure toutes les 2 images ; nouvelle recherche après deux mesures « changé »
puis deux « immobile ». « Changé » : luminosité ±15 %, netteté < 70 % ou > 150 % de la référence,
ou miniature 16 × 12 de l'image (cases rapportées à la moyenne) qui diffère de plus de 15 %
(`LIBCAMERA_QCOM_BPS_AF_SCENE` ; à 10 %, le tremblement de la main relance). Après une recherche
sans pic, nouvel essai 0,5 s plus tard, deux fois au plus. Mesuré : 130 à 900 ms, médiane vers
400 ms, contre 1,5 à 2,5 s pour le balayage complet d'avant ; les recherches les plus longues
sont celles des objets très proches.

### Hautes lumières (28 nov. 2026)

La boucle d'exposition vise une moyenne : un premier plan à l'ombre brûlait un mur au soleil.
Patch libcamera 0028 : échantillons ≥ 245 comptés ; plus d'éclaircissement au-delà de la moitié
de la part permise, pas de 0,9 (0,8 au-delà du double) tant que plus de 4 % de l'image est
presque blanche et que la moyenne reste au-dessus de 80 (`LIBCAMERA_QCOM_BPS_AE_CLIP`, en %).

### Autofocus à détection de phase (27 déc. 2026)

L'aperçu 1920 × 1080 vient maintenant du mode 4096 × 2304 à 60 i/s, réduit par l'IPE, et libcamera
(0041) capture à côté les images de phase (canal virtuel 1, 1360 × 1152). Il faut les patchs noyau
0951 et 0952, et dans `/lib/firmware` : `bps-params-4096x2304.bin`, `bps-abf-4096x2304.bin` et
`ipe-params-4096x2304-1920x1080.bin`. Sans eux, ou avec `LIBCAMERA_QCOM_PDAF=0`, rien ne change :
mode 1080p et autofocus à contraste.

- **Mesure** : dans la fenêtre de mise au point, sommes de 8 lignes, quatre colonnes moins les quatre
  précédentes, somme des écarts absolus pour ±12 pixels, par zones, puis médiane pondérée. Le filtre
  sur quatre colonnes compte : avec une différence simple, le décalage des images sombres est attiré
  vers ±2 pixels. Noir des images de phase à 16 dans ce mode.
- **Étalonnage** (balayage de 0 à 800 par pas de 40, 9 zones de l'image), zéro à −0,02 pixel, valable
  jusqu'à 400 à 600 pas de la position nette :

  | Mode | Images de phase | Pas par pixel | Noir | Lignes |
  |---|---|---|---|---|
  | 4096 × 2304, 60 i/s | 1360 × 1152 | 155 | 16 | doublées |
  | 4096 × 3072, 30 i/s | 1360 × 1528 | 165 | 64 | doublées |
  | zoom 2×, 30 i/s | 1360 × 768 | 78 | 64 | uniques |
  | 7680 × 4320, 30 i/s | 2560 × 1080 | 78 | 64 | uniques |

- **Recherche** : un mouvement vers la cible, contrôle, 50 à 70 ms après une touche (200 à 700 ms avec
  le contraste). Mise au point tenue : 20 mesures par seconde, sans bouger l'objectif.
- **Image bruitée** (plus de 0,42 de résidu) : la phase ne fait que l'approche, le contraste finit à
  130 pas autour au plus. En pièce sombre, 220 à 350 ms, mais l'objectif reste près du sujet (le
  contraste seul finissait parfois à 1023). Sans phase exploitable : contraste seul, comme avant.
- **Phase perdue une fois net** : pas de recherche si l'image n'a pas changé (netteté, niveau et
  miniature gardés comme référence tant que la phase est bonne).
- **Cadence** : 60,0 i/s sans image perdue une fois le BPS et l'IPE parallèles (0952). Mise en route
  de l'appli : environ 0,1 s de plus. Processeur : 27 % d'un cœur contre 15 %.
- **Reste** : sujets faits de lignes horizontales seules (le contraste s'en charge).

### Poses longues de nuit (28 déc. 2026)

libcamera 0043 accepte `ExposureTime` et `AnalogueGain` avec `AeEnable` à faux (jusqu'à la longueur
d'image maximale du capteur, 0,42 s sur le S5KHP1) et les donne dans les métadonnées de chaque image.
`plasma-camera-diting` 0022 s'en sert :

- **Quand** : gain du capteur au-delà de 35 % de son maximum, lampe éteinte.
- **Pose** : le mouvement est mesuré dans l'aperçu (une translation par moindres carrés sur des cases
  de 8 × 8 pixels, toutes les 0,2 s, médiane des 4 dernières) ; la pose permet 2,5 pixels de bougé au
  plus, 0,4 s au plus. Si elle ne dépasse pas 1,7 fois celle de l'aperçu, photo normale.
- **Durée** : 3 s de lumière dans le noir, moins quand il y en a plus ; 4 à 15 images. Image éclaircie
  jusqu'à une moyenne de 80, pas plus.
- **Résultat**, même scène, téléphone posé : bruit divisé par 2,2 à 3,1 sur la caméra principale
  (8 × 400 ms à gain 10,6 au lieu de 15 × 16,5 ms à gain 64), par 2,3 à 2,9 sur l'ultra grand-angle.
- `PLASMA_CAMERA_NIGHT=0` coupe la fonction. Capteur frontal et macro (ISP logiciel) : pas concernés.
- Pas encore essayé : téléphone tenu à la main, sujets en mouvement.

**Fautes mémoire à l'arrêt brutal** : tuer l'appli de force (1 fois sur 6 à l'essai) laisse le VFE finir
une image de phase dans une mémoire rendue ; le SMMU la bloque, sans conséquence. À corriger dans 0951
en attendant aussi la dernière image du dernier flux.

### Reflets roses (27 déc. 2026)

Petits reflets de la lampe roses sur les photos (rouge et bleu à 255, vert vers 220). Le capteur n'y
est pour rien : saturé, il donne 1023 sur les quatre positions, en 12 Mpx comme au zoom 2×. Sur une mire
de points flous (`reflets` de 0,5 à 5 pixels, jusqu'à 40 fois la saturation), une grande zone saturée
sort blanche du BPS, mais le bord des petits reflets prend un liseré rose de 20 à 40 niveaux, que
l'éclaircissement des ombres de la fusion porte à 50. `plasma-camera-diting` 0020 ramène au gris les
teintes roses à 8 pixels au plus d'un pixel blanc ou d'un point saturé isolé (sombre des quatre
côtés) ; un objet rose, même pâle et très éclairé, ne change pas.

L'aperçu et le 50 Mpx (0021) suivent la même règle dans la conversion NV12 vers RVB : 0,4 ms de plus par
image en 1080p, 2,8 ms si un tiers de l'image est blanc.

**Réglette d'exposition (libcamera 0042)** : en pièce sombre la boucle, déjà au maximum du capteur,
rattrapait toute correction négative, et une positive n'avait plus de marge. La correction part
maintenant de ce que le capteur peut donner ; une correction positive allonge la pose jusqu'à 1/15 s
(moyenne de l'image de 28 à 85 en 1×, de 40 à 98 au zoom, contre 47 figé). L'aperçu ralentit d'autant.

**Récupération de canal, à ne pas réessayer telle quelle** : le constructeur la règle avec les poids
16, 16, 16 (`0x388c`), le seuil 262143 divisé par la marge (`0x3890`, bits 13-31), l'étendue 12 et une
marge de 1,5 (gains divisés d'autant). Avec le découpage actuel, le BPS se bloque (délai dépassé) et il
faut redémarrer : le découpage est sans doute à recalculer avec elle.

### Pixels de phase : relevés du 28 novembre 2026

- 12 Mpx (`mode2`) : le capteur envoie la phase sur le canal virtuel 1 (DT 0x2b), 1360 × 1528
  RAW10, pas de ligne 1712 octets ; chaque ligne est doublée (764 lignes utiles), colonnes paires
  et impaires = vues gauche et droite, noir à 64. Patch noyau 0936 : le CSID 680 envoie le canal n
  sur le RDI n (le canal 0 était codé en dur).
- Étalonnage (`tools/camera/pd-disparite.py`, pose 4700, gain 1024) : disparité au centre
  monotone avec la position de l'objectif, nulle vers 250 (position nette), environ 1 pixel pour
  160 à 170 pas.
- 1080p (`mode6`) : géométrie de phase 1280 × 540 présente mais désactivée (page 0x4000 :
  0x0114 octet bas = canal de la phase, 0x0274 types de données, 0x0b08-0x0b0a, 0x0d00-0x0d02
  activation, 0x0d06/0x0d08 taille). Une fois recopiés depuis le 12 Mpx (`camregs-patch.py`),
  le flux arrive bien sur le canal 1 (864 000 octets par image), mais c'est une image réduite en
  damier sans aucune disparité (décalage mesuré 0 px sur une scène très floue, différence des
  vues non corrélée aux contours), et l'aperçu est abîmé : pas de PDAF en 1080p.
- Piste pour garder un aperçu fluide : le **mode5** (4096 × 2304, 16:9, même champ que le
  1080p, recadrage `0,1536,16384,9216`), exposé par le pilote `s5khp1`. Trame 2440 × 9280
  (0x0340 = 0x0988, 0x0342 = 0x2440), soit la moitié de celle du 12 Mpx : **60 i/s**, avec la
  phase activée (0x0114 = 0x0201, 0x0d00 = 0x0101) en **1360 × 1152** sur le canal 1. 1152
  lignes = densité du 12 Mpx ramenée au recadrage (1528 × ¾ ≈ 1146) : vraie phase probable,
  contrairement au 1080p. Sans doute le mode d'aperçu et de vidéo d'Android ; le 1080p à
  120 i/s (`mode6`) sert au ralenti, d'où sa phase coupée. Modes du module CamX avec phase :
  mode2 (4096 × 3072, 30 i/s, PD 1360 × 1528), mode3 (4096 × 2304 RAW12, 30 i/s), mode4
  (4096 × 2304, 30 i/s), mode5 (4096 × 2304, 60 i/s), mode9 (7680 × 4320, PD 2560 × 1080),
  mode10 (zoom 2× dans le capteur, 4096 × 3072, PD 1360 × 768) ; sans phase : mode6/mode7
  (1080p 120/240 i/s), mode8 (720p).
  À vérifier : flux de phase et cadence (capture manuelle 4096 × 2304, RDI1 en 1360 × 1152,
  ≈ 1,97 Mo par image), décalage gauche/droite sur une image floue ; puis tenue du BPS en
  4096 × 2304 à 60 i/s (4,5 fois plus de pixels que le 1080p, chauffe). Il faudrait aussi un
  bloc `bps-params-4096x2304.bin` (ombrage `bps-lsc.py --champ 0,1536,16384,9216`, débruitage
  `camx-abf.py --taille 4096x2304`) et que libcamera prenne ce mode pour l'aperçu quand le PDAF
  est actif, l'appli réduisant l'image.
- Reste dans tous les cas : deux RDI d'un même CSID en même temps dans CAMSS (aujourd'hui le
  second nœud vidéo redémarre la chaîne : -EBUSY), capture des deux nœuds dans libcamera, puis
  l'algorithme (cible ≈ position + disparité × 165, contraste pour finir, repli sur le contraste
  en faible lumière, sans texture ou sur des lignes horizontales seules).

### Autres caméras : le grand-angle S5K4H7 (28 nov. 2026)

Le BPS ne dépend pas du capteur ; il faut à chaque caméra ses fichiers, tirés de son propre
réglage (`com.qti.tuned.diting_sunny_s5k4h7_ultra.bin`, `vendor/lib64/camera`, hors dépôt).
Patch libcamera 0029 (`libcamera-diting` pkgrel 40) : libcamera cherche d'abord
`/lib/firmware/<nom>-<modèle>[-LxH].bin` (`bps-params-s5k4h7-3264x2448.bin`,
`bps-abf-s5k4h7-3264x2448.bin`, `bps-ccm-s5k4h7.bin`), puis l'ancien nom sans modèle (HP1).

Fabrication (chaque mode : 3264 × 2448 et 3264 × 1836, recadré en 0,306,3264,1836) :
- ombrage : `bps-lsc.py TUNED 3264x2448 --natif 3264x2448 [--champ …] --table lsc.bin`
  (tables `lsc41_bps_v2` : 4 × 221 gains R, Gr, Gb, B par indice de luminosité et température,
  coins ≈ × 3,4 en lumière normale, adoucis en basse lumière ; indice 300, 4000 K) ; `--iq`
  donne les octets 444-488 (blocs de 104, 8 sous-blocs de 13) ;
- découpage : `bps-striping.py libipebpsstriping.so 3264 2448 --in-format 2 --bayer 3 --iq …`
  avec tous les octets de `BpsIQSettings` du bloc ;
- débruitage : `camx-abf.py camera.qcom.so TUNED --instance 1 --taille 3264x2448`
  (`--gain 2 --table` pour le bloc, `--gains` pour la série lue par libcamera) ;
- couleurs : `bps-ccm-table.py TUNED bps-ccm-s5k4h7.bin --instance 4` (`cc13_ipe_v2`, 24
  régions ; `cc13_bps_v2` n'en a que 2) ; matrice de départ à 300 / 4000 K ;
- bloc : celui du HP1 en 1080p comme base (conversion YUV, courbe sRGB, saturation, noir 64 :
  même `bls12` que le HP1), `bps-bloc.py p1080.bin SORTIE --taille 3264x2448 --iq … --regs
  (ombrage, débruitage, matrice) --lsc … --sl … --lut 4,0x01003c08,abf.bin`.
Pas d'autofocus (pas de moteur de mise au point) : la boucle se coupe d'elle-même. L'aperçu
reste en 3264 × 2448 (aucun mode de 2048 pixels de large ou moins).


## IPE : préparation d'une première image (26 déc. 2026)

**Quel ELF lire.** Pour les tailles des blocs échangés, `CAMERA_ICP_480.elf`
(`CICP.FW.5.0-00006`) : elles sont égales à celles de la bibliothèque de découpage, et le code de
`CAMERA_ICP.mbn` (le firmware chargé) contient bien 848, 1324, 2120 et 11400.
`CAMERA_ICP.elf` (`CICP.FW.1.0-00118`) a un découpage plus ancien (832, 1292, 2056, 11176) ; il
reste utile pour les registres du Titan 680, que l'ELF 480 ne décrit pas.

| Structure | `CAMERA_ICP.elf` | `CAMERA_ICP_480.elf` et bibliothèque |
|---|---|---|
| `IpeFrameProcessData` | 35 100 | 35 100 |
| `IpeIQSettings` | 6 180 | 6 180 |
| `IpeStripingLibOutMultiFrame` (en-tête) | 11 176 | 11 400 |
| `IpeStripingLibOutPass` | 1 292 | 1 324 |
| `IpeStripingLibOutStripe` | 2 056 | 2 120 |
| `BpsStripingLibOutStripe` | 832 | 848 |

**Le découpage de l'IPE se calcule** : `tools/camera/ipe-striping.py LIB.so 1920 1080` donne
6 bandes de 320 pixels de sortie (4 pixels de marge de chaque côté), 13 bandes en 4096 × 3072.
La mise à l'échelle est acceptée (`--sortie 1280x720`). Les bandes vont de droite à gauche.
La fenêtre de zoom est obligatoire, sinon la bibliothèque rend `0xa0001`.

**Autotest d'une image** : patch noyau `0943` (appliqué par `make extraire`)
ajoute `icp_selftest_ipe_frame=1`, avec `icp_selftest_ipe_in=640,480`, `icp_selftest_ipe_sl=` et
`icp_selftest_ipe_iq=` (fichiers de `ipe-striping.py`, dans `/lib/firmware`). Une passe NV12 vers
NV12, tous les modules coupés, comparaison avec l'entrée. Les paramètres `icp_selftest_ipe_*` se
changent dans `/sys/module/qcom_camss_icp/parameters`, et écrire dans `icp_selftest_run` relance
l'autotest sans recharger le module.

**26 déc. 2026 : l'IPE traite des images sur le téléphone**, dès le premier envoi (`fw rc 0x0`,
`TopStatus 0x20`, `WrStatus 0x101`). Durée de la commande `FRAME_PROCESS` vue du noyau, horloges
IPE à 480 MHz :

| Entrée -> sortie | Bandes | Durée | Résultat |
|---|---|---|---|
| 640 × 480 -> 640 × 480 | 2 | — | aucun écart de plus de 2 niveaux |
| 1920 × 1080 -> 1920 × 1080 | 6 | 3,7 à 4,4 ms | luminance identique ; 0,8 % de la chrominance s'écarte de plus de 2 niveaux sur la mire |
| 1920 × 1080 -> 1280 × 720 | 6 | 3,8 ms | mire nette, pas de cassure visible entre bandes |
| 4096 × 3072 -> 4096 × 3072 | 13 | 11,0 ms | luminance identique, 47 écarts de chrominance |
| 4096 × 3072 -> 1440 × 1080 | 13 | 10,1 à 10,9 ms | mire nette, pas de cassure visible entre bandes |

Les écarts de chrominance viennent sans doute du passage 4:2:0 -> 4:4:4 -> 4:2:0 de l'IPE sur les
bords de couleurs vives (pas vérifié). Aucun programme CDM n'a été nécessaire pour cette passe
neutre.

**26 déc. 2026, suite : nœud V4L2 de l'IPE** (`camss-ipe.c`, patch noyau `0943`), `/dev/video19` sur
le téléphone, périphérique média `qcom-camss-ipe`. NV12 vers NV12. Les réglages et le découpage
sont lus au démarrage du flux dans `/lib/firmware/ipe-params-LxH-LxH.bin` (entrée puis sortie),
écrits par `ipe-striping.py … --sortie LxH --params DOSSIER`. Sans fichier pour ce couple de
tailles, `STREAMON` rend `ENOENT`. Essais : `v4l2-compliance` 49 sur 49 ; 1080p recopié à
l'octet près en luminance ; 1080p -> 720p, 3264 × 2448 -> 1632 × 1224 et 4096 × 3072 ->
1440 × 1080, ce dernier en 300 images à 11,3 ms chacune ; en même temps que la caméra par le BPS,
qui garde ses 30 i/s. Pas de recadrage ni de compression UBWC.

Rechargement sans redémarrer, si le firmware répond encore : `rmmod`, capture `cam`, `insmod`
(essayé une fois). Suite : libcamera, puis netteté et débruitage.

**26 déc. 2026, suite : l'IPE dans libcamera** (patch 0030, `libcamera-diting` 0.7.0-41). Le BPS
écrit l'image entière dans 3 tampons internes, l'IPE la réduit dans le tampon de l'application.
Chaque mode du capteur propose en plus les tailles qui ont un `ipe-params-LxH-LxH.bin` de même
rapport. Exposition, balance des blancs et mise au point se mesurent sur l'image réduite.
`LIBCAMERA_QCOM_IPE=0`, ou l'absence du module, rend le fonctionnement d'avant.

Grand-angle : aperçu par défaut en 1600 × 1200 au lieu de 3264 × 2448, à 30 i/s ; photo toujours
en 3264 × 2448. Conversion NV12 -> RGBA sur un cœur (`videoconvert`, 150 images) : 101 % d'un cœur
et ≈ 24 i/s avant, 57 % et ≈ 28 i/s démarrage compris avec l'IPE. HP1 : aperçu par défaut inchangé
(1920 × 1080 à 60 i/s, BPS seul), 1600 × 1200 possible depuis le mode 12 Mpx à 30 i/s.
Largeurs à choisir multiples de 64 : plasma-camera ne sait pas importer les autres. Pas encore
jugé sur une scène éclairée (objectif masqué pendant les essais), ni dans plasma-camera.

## IPE : netteté et débruitage (27 déc. 2026)

`tools/camera/camx-ipe.py` exécute dans unicorn le calcul de CamX (`IPEASF341CalculateSetting`,
`IPEHNR101CalculateSetting`, puis `CreateCmdList`) avec la région du fichier de réglage du capteur,
et relève les registres et les tables. Déclencheurs : compression dynamique, zoom, HDR, gain.

| Module | Registres | Tables (DMI) | Programme | Tableau | `IpeIQSettings` |
|---|---|---|---|---|---|
| HNR 1.0.1 | `0x10268` (48) | `0x10208`, 1 à 6 | 22 | avant LTM (`+0x100`) | 3360 |
| ASF 3.4.1 | `0x11c68` à `0x11d98` | `0x11c08`, 1 à 6, 9 à 11 | 20 | après LTM (`+0x198`) | 3312 |

Les champs `cdmProgramArrayPreLtmAddr`… sont des décalages depuis `cdmProgramArrayBase`. Dans chaque
tableau, d'abord les registres (programme 72, commandes REG_CONT), puis les tables.

Constaté sur le téléphone (12 Mpx, 14 à 16 ms par image) :

- le découpage doit être recalculé avec les modules actifs (`ipe-striping.py --reglage`) : sinon
  l'image est décalée de quelques pixels ;
- les bornes de sortie (`displayClampParameters`) sont sur 8 bits : 255. Avec 1023, l'arrondi de
  1022 donne 256, donc un filet noir autour des blancs ;
- la netteté de Xiaomi raidit les contours de 65 % mais double presque le bruit des zones unies ;
- le HNR de Xiaomi est presque neutre dans ces modes (le bruit est déjà traité avant). Poussé, il
  divise le bruit par 2 à 3 mais efface les détails : non retenu.

**Dans Plasma Camera** (patch 0015) : l'IPE accentue l'image issue de la fusion ; seule la
différence qu'elle apporte est ajoutée, et seulement sur les contours de plusieurs pixels (patch
0019) : sinon le bruit des ombres, creusé puis éclairci, donne des points noirs. Contours +27 %, 536
points noirs par Mpx contre 848 avec l'ancienne accentuation. 30 ms. Sans fichier de réglage
ou sans IPE (frontal, macro) : accentuation du processeur, comme avant.

Les fichiers se fabriquent sur le téléphone, avec `camera.qcom.so`, `libipebpsstriping.so` et les
réglages des capteurs dans `~/device-data` (jamais dans le dépôt, ni les fichiers produits) :

```
cd tools/camera; D=~/device-data
python3 camx-ipe.py tout $D/camera.qcom.so $D/com.qti.tuned.diting_semco_s5khp1_wide.bin --instance 228 --gain 8 -o /tmp/r.bin
python3 ipe-striping.py $D/libipebpsstriping.so 4096 3072 --reglage /tmp/r.bin --params /tmp
python3 camx-ipe.py tout $D/camera.qcom.so $D/com.qti.tuned.diting_sunny_s5k4h7_ultra.bin --instance 468 --gain 8 --taille 3264x2448 -o /tmp/r.bin
python3 ipe-striping.py $D/libipebpsstriping.so 3264 2448 --reglage /tmp/r.bin --params /tmp
sudo cp /tmp/ipe-params-4096x3072-4096x3072.bin /tmp/ipe-params-3264x2448-3264x2448.bin /lib/firmware/
```

## Photo 50 Mpx et zoom continu (27 déc. 2026)

- **50 Mpx** : mode 8192 × 6144 du HP1 (22 i/s). 20 bandes pour le BPS (24 Ko : patch noyau 0949), 29 pour
  l'IPE ; IPE 36 ms par image. libcamera n'annonce la taille que si `bps-params-8192x6144.bin` existe
  (patch 0040). Plasma Camera (0017) : bouton 12M / 50M, 5 images fusionnées au plus, 5 s en tout, JPEG
  de 20 Mo en qualité 95 ; il faut 2,6 Go de mémoire disponible.
- **Zoom** (0016) : 1× à 10×, mode 2× du capteur à partir de 2×, recadrage après la fusion pour le reste.
- **HDR** (0018) : les images sombres suivent le mouvement de la caméra, interpolé entre les blocs ; un
  rideau qui bouge donnait des bords carrés.
- **Démarrage** : le bus I2C des caméras a parfois un délai ; s'il tombe sur l'identification du HP1, plus
  aucune caméra. `camera-icp.service` relance la détection, et le pilote relit l'identifiant (0950).

Fabrication des fichiers, dans `tools/camera`, avec `D=~/device-data` et `F=/lib/firmware/bps-params-4096x3072.bin` :

```sh
L=$(./bps-lsc.py hp1-eeprom.bin 8192x6144 --iq); R=$(./bps-lsc.py hp1-eeprom.bin 8192x6144 --table lsc8.bin)
IQ=$(./bps-bloc.py $F | sed -n 's/.*BpsIQSettings : //p')
./bps-striping.py $D/libipebpsstriping.so 8192 6144 --iq $IQ,$L --in-format 2 --bayer 3 -o sl8.bin
./bps-bloc.py $F bps-params-8192x6144.bin --taille 8192x6144 --sl sl8.bin --lsc lsc8.bin --iq $L --regs $R
./camx-abf.py $D/camera.qcom.so $D/com.qti.tuned.diting_semco_s5khp1_wide.bin --taille 8192x6144 --gains bps-abf-8192x6144.bin
./camx-ipe.py tout $D/camera.qcom.so $D/com.qti.tuned.diting_semco_s5khp1_wide.bin --instance 228 --gain 8 --taille 8192x6144 -o r.bin
./ipe-striping.py $D/libipebpsstriping.so 8192 6144 --reglage r.bin --params .
sudo cp bps-params-8192x6144.bin bps-abf-8192x6144.bin ipe-params-8192x6144-8192x6144.bin /lib/firmware/
```

## Stabilisation du viseur zoomé (28 décembre 2026)

Patch `0023` de plasma-camera (`gyroscope.cpp`, `stabilizer.cpp`). `PLASMA_CAMERA_EIS=0` désactive,
`=log` écrit les angles.

- **Gyroscope** : LSM6DSO du SLPI, lu directement par QRTR (service 400, noeud 9, protobufs de libssc),
  type `gyro`, fréquences 26 à 416 Hz. À 416 Hz : 424 mesures/s mesurées, intervalle constant de
  2,356 ms, reçues 4,5 ms après leur heure. L'horodatage est le compteur système à 19,2 MHz
  (`cntvct_el0`), donc la même horloge que les images. Axes = ceux du téléphone.
- **Mesure en main** (900 images 1280 x 720, HP1, comparées au gyroscope) : le mouvement de l'image
  suit la rotation avec une cohérence de 0,99 entre 0,7 et 11 Hz, sans déphasage : sous Linux,
  la stabilisation optique du HP1 ne compense rien (l'hypothèse d'un OIS autonome, plus haut, est fausse). Focale 0,73 fois la largeur de l'image, lecture du capteur
  d'environ 15 ms en 4096 x 2304. Celles des autres modes sont calculées, pas mesurées.
- **Filtre** : la vue suit la vitesse lissée du téléphone, avec un rappel lent, dans la limite de 35 % de
  la partie affichée. Rejoué sur cet enregistrement, le tremblement (au-dessus de 2 Hz) est divisé par
  6,3 au zoom numérique 1,5, 6,2 à 3 et 3,9 à 5 ; l'erreur de mesure limite le gain à 7,8.
- **Limites** : rien sans marge (1x, et 2x exactement où le capteur lit juste la partie affichée) ;
  caméra principale seulement ; les photos restent centrées.

## OIS par le processeur de capteurs (28 décembre 2026)

**Fonctionne.** L'OIS de la caméra principale est piloté par le SLPI (capteur virtuel `ois_manager`, vendeur
« Xiaomi »), qui attend qu'un client le démarre : d'où l'absence de noeud OIS dans le dtbo, la section
`diting_ois` vide et le silence du bus CCI. Format lu dans `camera.qcom.so` et `libsnsapi.so`.

- Même transport que le gyroscope (QRTR, service 400). Démarrage : message 525, `sns_set_ois_mode`, sept
  int32 : 1 xgain, 2 ygain, 3 xdelay, 4 ydelay, 5 xoffset, 6 yoffset, 7 mode. Arrêt : message 10.
  Message 526, `sns_ois_config` (non essayé) : 1 mode, 2 position (x << 16 | y), 3 drift.
- Modes essayés : 0 stabilise, 1 et 5 gardent l'objectif au centre, 2 à 4 variantes (4 revient plus vite).
- Gains et retards : EEPROM du module, octets de poids fort d'abord, gain sur 16 bits puis retard sur 8 :
  X en 0x1a46, Y en 0x1a66. Décalage en rad/s x 1e6, ajouté à x et retranché de y dans la mesure rendue.
- Mesures : message 1024, 1000 par seconde, six flottants : rotation x et y (degrés/s), position demandée
  x et y, position de l'objectif x et y (centre 2128, 1984).
- **Mesure en main** (HP1, 1280 x 720, 6 s sans puis 9 s avec) : mouvement de l'image 0,34 px par image sans,
  0,075 avec ; image / gyroscope de 1,0 à 1,2 sans, 0,03 à 0,12 entre 1 et 6 Hz avec (0,33 au pire, x, 6 à 12 Hz).
- `plasma-camera-diting` 0024 le démarre avec la caméra principale (aperçu et photos) et apprend le décalage
  quand le téléphone est posé. `PLASMA_CAMERA_OIS=0` le coupe ; le viseur zoomé est alors stabilisé par
  l'image (0023), les deux ne s'ajoutent pas.

## Couleurs fausses des détails fins, exposition des autres caméras (28 décembre 2026)

- **Rose, violet et bleu sur les feuilles, brindilles et petits cailloux** : ce n'est pas seulement le bord des
  reflets blancs (0020, 0021). Quand un détail est aussi fin que la mosaïque du capteur, le dématriçage lui donne du
  rouge et du bleu sans son vert, à tous les niveaux de lumière. `plasma-camera-diting` 0025 (`fringes.cpp`) :
  ouverture morphologique du rose (min de Cb et Cr) et du bleu ; ce qui est plus étroit que 7 pixels de chroma
  (9 en 50 Mpx, 5 dans l'aperçu) et à côté d'un contraste de luminance perd l'excès. Rien pour les
  surfaces plus larges ou unies. Coût : 2,6 ms par image d'aperçu 1080p. Limite : un vrai petit point rose ou bleu pâlit.
- **Réglette d'exposition, frontale et macro** (libcamera 0044) : la boucle cherchait l'exposition avec la
  correction ; capteur déjà au maximum (pièce sombre), elle l'annulait. Elle garde maintenant l'exposition sans
  correction, l'ajoute ensuite, et donne en numérique (jusqu'à 4x) ce que le capteur ne peut plus.
- **Interface** : la fusion passe derrière elle (nice 10) ; le journal signale « Interface: no answer for … ms ».

## Vidéo 4K (28 déc. 2026)

`ipe-striping.py libipebpsstriping.so 4096 2304 --sortie 3840x2160 --params DOSSIER`, puis copier
`ipe-params-4096x2304-3840x2160.bin` dans `/lib/firmware` : la caméra principale propose le 3840 × 2160 à
60 i/s (`cam`, 90 images), comme le 1920 × 1080. Même chose pour 2560 × 1440. Plasma Camera (0026)
prend ce flux en mode vidéo, réduit de moitié pour l'aperçu, et donne le NV12 à l'encodeur du SoC
sans passer par FFmpeg, dont l'enveloppe V4L2 échoue avec ce pilote. L'encodeur seul : 4K à 132 i/s
en H.264 et 163 en HEVC.

**8K** (même jour) : `mode9` du HP1, centre de 15360 × 8640 en 2 × 2. Mêmes commandes que pour le 50 Mpx, avec
`7680x4320 --champ 512,1824,15360,8640` pour `bps-lsc.py` ; seuls `bps-params-7680x4320.bin` et
`bps-abf-7680x4320.bin` sont nécessaires (pas d'IPE). Le BPS prend 29 ms par image à 480 MHz et ne tient
plus quand la mémoire est chargée : 600 MHz et tension nominale au-delà de 30 Mpx (noyau 0955). L'encodeur
tient 43 i/s en HEVC.

**Autres caméras en 16:9** (même jour, `plasma-camera-diting` 0028, libcamera 0046). La frontale filmait en 4:3
et à 20 i/s dans le noir : l'ISP logiciel n'y était pour rien (9 à 12 ms par image), la boucle d'exposition
allongeait la pose à 50 ms. `FrameDurationLimits` borne maintenant la durée d'image de l'ISP logiciel ; ce que la
pose perd est rendu par le gain numérique, dans la limite de 4. La frontale prend son mode 2592 × 1458, toute la
largeur du capteur ; la macro n'a pas de mode 16:9, l'ISP y découpe 1536 × 864.

L'encodeur du SoC refuse les images dont la largeur n'est pas un multiple de 128 (`session error 0x1000005` à
1600, 1632 et 3264 de large, bon à 3200 et 3328) ; la hauteur est libre. L'ultra grand-angle (3264 × 1836) est donc
enregistré sur ses 3200 × 1800 pixels du centre.

## Photos HEIF (28 déc. 2026)

`plasma-camera-diting` 0029, réglage « Photo format ». L'encodeur du SoC fait du HEVC 8 bits à qualité constante
(`FRAME_RC_ENABLE` à 0, QP 14, 18 pour le 50 Mpx), pleine plage BT.601 comme le JPEG ; l'application écrit le
conteneur et l'EXIF (`heifwriter.cpp`). Sur cinq photos prises en JPEG 100, à QP 14 : 1,0 à 4,4 Mo au lieu de 6,8 à
15,2, PSNR 39 à 44 dB, entre un JPEG 90 et un JPEG 95 pour un peu moins que le poids du premier.

- **Tuiles** d'environ 1024 × 1536 : libheif les décode en parallèle. 12 Mpx d'un seul bloc : 1,2 s à l'ouverture ;
  en 4 × 2 : 0,45 s, même poids, pas d'écart mesurable aux jointures. Cela règle aussi les largeurs qui ne sont pas des
  multiples de 128.
- **GOP** : même à 1, le micrologiciel met une image prédite après chaque image clé. Chaque tuile est envoyée
  deux fois, la seconde est jetée.
- Les réglages de qualité doivent précéder le recadrage (`S_SELECTION`) : le pilote y calcule la taille des tampons codés.
- L'encodeur ne marque pas ses images clés (`V4L2_BUF_FLAG_KEYFRAME` absent) : il faut lire le type des unités.

## Ralentis (28 déc. 2026)

1080p à 120 et 240 i/s avec la caméra principale (`plasma-camera-diting` 0030, libcamera 0047, noyau 0956 et 0957).

- **Mode du capteur** : `CameraConfiguration::sensorConfig` avec une sortie de 1920 × 1080 choisit `mode6`, au lieu du
  4096 × 2304 réduit par l'IPE. `mode7` (240 i/s) n'en diffère que par la trame, 1302 lignes au lieu de 2606 : le
  pilote laisse VBLANK descendre jusque-là, et `FrameDurationLimits` fixe la cadence.
- **BPS** : 3,7 ms par image à 480 MHz (265 i/s au mieux), pour 4,2 ms disponibles : 8 % des images perdues. À 600 MHz et
  avec 12 tampons au lieu de 4 (50 ms d'avance au lieu de 17), aucune : 5 052 images en 21 s, écart maximal 4,7 ms.
- **Boucles d'exposition et de mise au point** : elles comptent en images. Une image sur 2 ou sur 4 leur suffit ; sinon
  l'objectif n'a que 20 ms pour se poser et la recherche ne trouve rien.
- **Lumière** : la pose ne dépasse pas 8,3 ms à 120 i/s et 4,2 ms à 240, les vidéos sont donc sombres en intérieur, et une
  lampe sur secteur peut y papilloter.
- **Fichier** : images étirées à 30 i/s, 1,5 fois le débit d'une vidéo HD. L'encodeur compte son débit d'après les
  dates des images, pas d'après la cadence annoncée. `mode8` (720p, 480 i/s) : voir plus bas.

## Mode Pro et fichiers bruts (28 déc. 2026)

`plasma-camera-diting` 0031, libcamera 0048.

- **Pose et gain** : `ExposureTime` ou `AnalogueGain` sans couper `AeEnable` ; la boucle cherche celui qui manque, et
  s'arrête si les deux sont donnés (la mise au point continue). Même chose dans l'ISP logiciel. En vidéo, la pose est
  limitée à la durée d'une image.
- **Balance des blancs** : `AwbEnable` à faux et `ColourTemperature`. Les gains viennent de la ligne des illuminants de
  `bps-ccm`, la matrice de couleurs suit. Sans ce fichier (frontale, macro), le réglage n'est pas proposé.
- **ISO** : 50 × gain du capteur, estimation ; aucun capteur n'est étalonné.
- **Photo** avec une pose ou un gain choisi : ni poses longues de nuit, ni HDR, ni ombres relevées ; la rafale est limitée à
  1,2 s en tout.
- **DNG** : après la rafale, une configuration brute seule (`StreamRole::Raw`), 4e image gardée, exposition reprise par
  libcamera. Écrit par `dngwriter.cpp`, 10 bits non compressés, noir 64. Vérifié avec LibRaw sur un fichier synthétique, et
  sur des photos : les trois couleurs s'équilibrent à 6 % près avec la balance enregistrée (HP1).

## Mode portrait (28 déc. 2026)

Étude, puis première version (`plasma-camera-diting` 0032, `portrait.cpp`).

- **Détourage** : RobustVideoMatting (MobileNetV3, 7,5 Mo en fp16) donne un masque à bords doux, meilleur que
  u2netp et U²-Net humain sur le portrait d'essai. OpenCV 5.1, déjà présent, l'exécute seul (écart de 0,0005 avec ONNX Runtime ;
  demander les six sorties à `forward`). Sur le processeur du téléphone : 0,33 s en 768 × 1024.
- **Flou** : disque en lumière linéaire, 0,05 s au quart de la taille pour 12 Mpx. Le fond se floute sans les pixels du
  sujet (poids 1 - masque), sinon une auréole entoure la personne.
- **Phase** (4096 × 2304, scène d'intérieur, 12 images) : décalage mesuré à 0,03-0,05 pixel près par zone, pour des écarts de
  profondeur de 0,6 à 0,9 pixel, mais 20 à 34 % des zones seulement sont exploitables (il faut des contours verticaux et de la
  lumière). Assez pour dire si un objet est au niveau du sujet ou derrière lui, pas pour une carte de profondeur complète.
- **Limite du modèle seul** : les personnes uniquement ; un objet tenu en main part dans le flou.
- **Réglage du réseau** : image de 1024 pixels de long, vue d'ensemble à 384 et deux passages. À 512, un trou restait dans
  les vêtements.
- **Demi-précision** : sur ARM, OpenCV 5.1 rend les sorties du réseau en `CV_16F` ; lues comme des `float`, elles donnent un
  masque faux et un plantage. Les convertir.
- **Personne ou non** : au moins 1,5 % de l'image, et 65 % du masque franc (au-dessus de 0,9, rapporté à ce qui dépasse 0,1).
  Portraits d'essai : 0,94 à 0,97 ; pièce sombre sans portrait : 0,03 à 0,56, une fois 0,82.
- **Bords** : filtre guidé par la photo pleine taille, couleurs du sujet corrigées de celles du fond.
- Le réseau est téléchargé par le PKGBUILD depuis la page de ses auteurs (code en GPL-3.0, licence des poids non précisée).

## Anti-scintillement (28 déc. 2026)

libcamera 0049 (`AeFlickerMode`, `AeFlickerPeriod`), `plasma-camera-diting` 0033, réglage 50 Hz par défaut.

- La pose est un nombre entier de périodes de la lampe dès que la lumière en permet une ; en dessous, elle est laissée
  telle quelle. Dans le noir, l'ISP matériel descend à deux périodes : 20 ms, 50 i/s dans l'aperçu au lieu de 16,5 ms à 60.
- Essai avec la lampe du téléphone allumée et éteinte 100 fois par seconde (`white:flash`) : variation des lignes d'une image à
  l'autre de 3,8 % à 15 ms, 1,5 % à 10 ms, 1,3 % à 20 ms ; en automatique, 2,2 % sans protection et 0,9 % avec.
- Les vidéos de l'ISP matériel fixent maintenant la cadence du capteur (`FrameDurationLimits`) : à 30 i/s, la pose monte à
  30 ms dans le noir au lieu de 16,5 ; à 60 i/s, elle descend à 10 ms.

## Vidéos stables à l'ultra grand-angle (28 déc. 2026)

`plasma-camera-diting` 0034, réglage « Steady videos of the wide camera », actif par défaut. Cette caméra n'a pas de stabilisation
optique : la vidéo prend 2944 × 1656 pixels des 3264 × 1836, et le reste suit le gyroscope (`stabilizer.cpp`).

- **Focale** : 1575 pixels au centre (0,4825 de la largeur), mesurée sans bouger le téléphone, en comparant la même scène avec la
  caméra principale (0,73) : 577 points concordants, échelle 1,053, rotation 0,26°. Les deux capteurs ont la même orientation.
- **Lecture** : 13,2 µs par ligne, 24,2 ms en 16:9, 32,3 ms en 4:3 (corrige aussi la déformation des lignes).
- Marge : 160 pixels de chaque côté, environ 6° au centre. La distorsion de l'objectif n'est pas prise en compte : les bords peuvent
  onduler.
- **Portraits** de nuit : poses limitées à 60 ms au lieu de 400.

## Arrière-plan et démarrage de l'appli (28 déc. 2026)

`plasma-camera-diting` 0035.

- **Fenêtre cachée** (écran verrouillé, autre application) pendant 1,5 s : la caméra, le gyroscope et la stabilisation s'arrêtent.
  Charge de l'appli : 110 % d'un cœur avant, 0 après. Au retour, première image en 0,2 à 0,55 s, avec le même zoom et le même mode.
  Une vidéo, une photo ou le retardateur en cours vont jusqu'au bout avant l'arrêt.
- **Démarrage** : la caméra part pendant la construction de l'interface, et OpenCV (une centaine de bibliothèques) n'est chargé
  qu'au premier portrait, depuis `/usr/lib/plasma-camera/plasma-camera-portrait.so`. Du lancement à la première image : environ
  1,3 s au lieu de 1,75 (essai dans un KWin caché, fichiers déjà en mémoire).
- Reste : environ 0,25 s de construction de l'interface, avant que la fenêtre s'affiche.

## Aperçu du flou en mode Portrait (29 déc. 2026)

`plasma-camera-diting` 0036. Le réseau des portraits regarde une image de 256 × 192 dans un fil à part, et le GPU floute ce qui
n'est pas une personne (`PortraitView`, `MultiEffect`).

| Processeurs | 192 × 144 | 256 × 192 | 384 × 288 |
|---|---|---|---|
| 1 | 102 ms | 180 ms | 394 ms |
| 2 | 65 ms | 114 ms | 251 ms |
| 4 | 40 ms | 70 ms | 152 ms |

- Retenu : 256 × 192 sur 2 processeurs, 5 images par seconde avec quelqu'un, 2,5 sans.
- Le viseur garde sa cadence (caméra principale : 50 images/s avec ou sans). Processeur : 100 % d'un cœur en photo, 166 % en
  portrait sans personne ; environ 125 % de plus avec quelqu'un (mesuré sans caméra). Mémoire : une centaine de Mo de plus.
- Le contour a environ 0,2 s de retard sur les mouvements ; flou un peu différent de la photo, qui a son propre calcul.
- `MultiEffect` ne regarde qu'une fois si son masque a une texture : `layer.enabled` doit être vrai dès le départ.
- Essayé sur un portrait du domaine public, dans une seule position du téléphone (couché) ; pas encore droit, ni avec la frontale, ni
  sur une vraie personne.

## Zoom 4× du capteur : étude (29 déc. 2026)

Sans nouveau module : pendant un flux 4096 × 3072, la table du `mode0` (pleine résolution, un pixel sur un) est écrite dans le
capteur depuis l'espace utilisateur, puis la fenêtre par les registres standard (0x0344 à 0x0352), trame de 3500 lignes.

- **La fenêtre marche** : 4096 × 3072 pixels du centre à 24 images/s, au lieu de 6,5 pour l'image entière.
- **Les couleurs sortent par blocs de 4 × 4 pixels identiques**, pas en Bayer : moyennes par position de période 8. Le BPS ne sait
  pas lire ce motif, il faudrait le convertir avant.
- **Détail réel** : spectre croisé de deux moyennes de 16 images (le bruit s'annule), moins celui d'une image floue (bruit fixe).
  Dans une pièce peu éclairée, le signal tombe d'un facteur 4 par bande et rejoint le bruit fixe vers 0,25 cycle par pixel de
  0,64 µm, la limite du mode 2×. Le 4× n'y apporterait presque rien. À refaire sur un texte imprimé en plein jour.
- Refait le 30 déc. 2026, moyennes de 32 images, mise au point cherchée à chaque fois, signal net moins signal flou rapporté au
  flou, par cycles par pixel natif :

  | Scène | 0,125-0,18 | 0,18-0,25 | 0,25-0,32 | 0,32-0,40 | 0,40-0,50 |
  |---|---|---|---|---|---|
  | intérieur, gain 17× (32× en 4×) | 6,75 | 5,15 | 0,26 | 0,74 | 0,43 |
  | points très lumineux, gain 1× | 2,70 | 1,03 | -0,02 | 0,08 | 0,03 |

  Le signal s'effondre à 0,25, là où s'arrête déjà le 2×. Côte à côte sur trois détails contrastés de la première scène, le 2× agrandi
  et le 4× montrent les mêmes contours, même en moyennant 32 images. Le bord en biais n'a rien donné (pas de bord exploitable).
- À gain et pose égaux, le `mode0` est au moins aussi lumineux que le 2× : ne pas multiplier le gain par 4.
- Conclusion d'alors : rien à gagner. Fausse en plein soleil, voir « Photo 200 Mpx et zoom 4× ».

## Flash (29 déc. 2026)

`plasma-camera-diting` 0037 ; règle udev élargie à `flash_brightness`, `flash_timeout` et `flash_strobe`.

- Lumière mesurée (pose fixe) : lampe 2,5, éclair à 0,5 A 5, à 1 A 9 puis 7 après 0,3 s, à 1,5 A 12 puis 7 en 0,2 s. Retenu : 1 A.
- La lampe s'allume une fois la caméra prête, l'exposition se règle, puis l'éclair la remplace. Pose et gain sont divisés par ce
  qu'il ajoute, moitié sur chacun : 17 ms au gain 16 au lieu de 30 ms au gain 26, avec le même bruit. Lumière allumée environ 0,9 s
  au lieu de 1,2 à 1,5.
- Éclair lancé par-dessus la lampe : écrire 0 puis 1 dans `flash_strobe`. Sans le 0, rien ne s'allume ; et éteindre la lampe par
  `brightness` juste avant éteint aussi l'éclair, un peu plus tard.
- 50 Mpx : la sensibilité du mode diffère de celle du viseur, l'ajout de la lampe n'est pas mesuré ; la lampe reste seule.

## Ralenti à 480 images/s, ISP plus rapide (29 déc. 2026)

- **Capteur** : `mode8`, 1280 × 720, 10240 × 5760 pixels du centre (champ réduit de 1,6). libcamera ne le prend que sur demande
  (`sensorConfig`, sortie 1280 × 720), et n'annonce 2 083 µs que si `bps-params-1280x720.bin` existe.
- **BPS** : 320 images/s seulement en 720p, presque sans effet de l'horloge. Il attendait le processeur entre deux images
  (interruption, deux réveils, réglages recopiés). Patch noyau 0958 : deux images dans la file du micrologiciel, chacune avec son
  tampon de commandes, et réglages recopiés seulement quand ils changent. Sortie identique au bit près à l'ancien pilote.

| Taille | avant, 480 MHz | avant, 600 MHz | 0958, 480 MHz | 0958, 600 MHz |
|---|---|---|---|---|
| 1280 × 720 | 315 | 323 (jusqu'à 507, processeur éveillé) | 634 | 848 |
| 1920 × 1080 | 264 | 295 | 375 | 441 |

- **Résultat** : 5 281 et 5 295 images en 11 s, aucune perdue par l'appli ; il manque parfois une image isolée. Lecture à 30 i/s :
  16 fois plus lent. La pose ne dépasse pas 2 ms : plein soleil nécessaire.
- Fichiers de l'ISP, dans `tools/camera` (mêmes `D` et `F` que pour le 50 Mpx), avec `C="1280x720 --champ 3072,3296,10240,5760"` :

```sh
L=$(./bps-lsc.py hp1-eeprom.bin $C --iq); R=$(./bps-lsc.py hp1-eeprom.bin $C --table lsc7.bin)
IQ=$(./bps-bloc.py $F | sed -n 's/.*BpsIQSettings : //p')
./bps-striping.py $D/libipebpsstriping.so 1280 720 --iq $IQ,$L --in-format 2 --bayer 3 -o sl7.bin
./bps-bloc.py $F bps-params-1280x720.bin --taille 1280x720 --sl sl7.bin --lsc lsc7.bin --iq $L --regs $R
./camx-abf.py $D/camera.qcom.so $D/com.qti.tuned.diting_semco_s5khp1_wide.bin --taille 1280x720 --gains bps-abf-1280x720.bin
sudo cp bps-params-1280x720.bin bps-abf-1280x720.bin /lib/firmware/
```

## Vidéo HDR : ISP et encodeur en 10 bits (29 déc. 2026)

Les deux blocs matériels savent le faire ; l'appli s'en sert depuis `plasma-camera-diting` 0039, voir plus bas.

- **BPS** (noyau 0961) : sortie P010 (format 19 du micrologiciel). Les bornes de sortie du bloc de réglages (octets 780 et 788 de
  `BpsIQSettings`) sont à 255 : sans les passer à 1023, tout ce qui dépasse 255 sur 1023 est coupé. Rampe de test : 625 niveaux
  en 10 bits, 223 en 8 bits. 91 images/s en 4096 × 2304. Un bloc à 1023 ne convient plus à la sortie NV12 (les blancs débordent).
- **Encodeur** (noyau 0960) : entrée P010, HEVC Main 10. Rampe de 877 niveaux : 64 dB, 879 niveaux relus.
- Pour essayer un bloc sans toucher à l'original : `/sys/module/firmware_class/parameters/path` désigne un dossier lu avant
  `/lib/firmware` ; le vider ensuite.
- **8K** : le premier enregistrement après le chargement des pilotes perd 2 à 4 images d'un coup, pas les suivants. Cause non
  cherchée.

## Vidéo HDR (HLG) dans l'appli (29 déc. 2026)

`plasma-camera-diting` 0039, libcamera 0051, noyau 0960 et 0961. Réglage « HDR videos in 4K, 30 FPS », coupé par défaut ; caméra
principale, 4K à 30 images/s, sans le zoom 2× du capteur (zoom numérique seulement).

- **Second flux P010** 4096 × 2304 à côté d'un viseur NV12 1920 × 1080 : mise au point, exposition et balance des blancs restent
  mesurées sur le viseur. Le P010 n'est demandé que pendant l'enregistrement. L'appli garde 3840 × 2160 du centre.
- **Réglages** faits par libcamera à partir de ceux du moment : bornes à 1023, courbe HLG, conversion BT.2020 en plage limitée,
  matrice de couleurs prolongée vers les primaires BT.2020.
- **Pose** 3,8 fois plus courte (1,9 diaphragme) : le blanc du viseur tombe à 75 % du signal, comme le demande BT.2408. La courbe du
  viseur compense, il garde sa clarté habituelle.
- **Fichier** : HEVC Main 10, `bt2020nc/bt2020/arib-std-b67`, relu par FFmpeg.
- **Mesures**, même scène filmée en HDR puis en ordinaire : pixels au maximum 5,2 à 5,7 % contre 7,6 à 8,3 % ; teintes proches (R/G
  0,88 à 0,89 contre 0,82 à 0,85), saturation un peu plus faible. 60 s sans image perdue.
- **Limites** : une seule pose par image, donc plus de bruit dans les ombres (non mesuré) ; pas de nettoyage du bruit de couleur
  comme en vidéo ordinaire ; pas encore vu sur un écran HDR.

## Photo 200 Mpx et zoom 4× (30 déc. 2026)

`plasma-camera-diting` 0040, libcamera 0052, noyau 0962. Bouton 12M / 50M / 200M en photo ; zoom 4× du capteur pour les photos dès 4×.

- **Capteur** : `mode0`, 16384 × 12288 à 6,5 images/s, 252 Mo par image ; ou ses 4096 × 3072 pixels du centre. Brut seulement :
  couleurs par blocs de 4 × 4 (ordre G B / R G), plus large que ce que prend le BPS.
- **Principe** : la photo ordinaire (rafale, HDR, couleurs) est prise d'abord, puis une image brute. Celle-ci ne donne que le détail
  fin, le reste vient de la photo agrandie. Les blocs sont ramenés à la lumière avec les couleurs de la photo, le calage se fait
  par carrés de 64 pixels. Pas de détail là où une couleur sature, où les couleurs changent d'un bloc au suivant, où les deux images
  ne se ressemblent pas, ou sous le bruit (modèle tiré de l'image elle-même).
- **Pixels vides** : le capteur rend parfois 0 sur quelques dizaines de pixels d'une rangée ; remplacés par la rangée voisine.
- **Durées** : environ 1 s de prise en plus, puis 1,5 s de calcul et 3 s d'écriture pour 200 Mpx ; 0,2 s pour le 4×. L'image de
  200 Mpx est calculée par bandes pendant la compression, jamais entière en mémoire (JPEG, 14 Mo, tournée par l'EXIF).
- **Conditions** : gain de 8 au plus et 2,2 Go libres ; sinon photo ordinaire, avec un message pour 200 Mpx. Avec assez de lumière, le flash
  reste éteint, même réglé sur « toujours ».
  `PLASMA_CAMERA_FINE=1` ne tient pas compte de la lumière (essais).
- **Ouverture** : Qt refuse les images de plus de 256 Mo décodées ; `/usr/lib/environment.d/60-grandes-photos.conf` monte la limite à
  1 Go (à la prochaine session). Koko : pointe à 1,6 Go.
- **Quatre images brutes** depuis `plasma-camera-diting` 60 : chacune est calée à part sur la photo, puis elles sont moyennées. Le détail
  est nettoyé en deux parts, la plus fine à part. Environ 3 s sans bouger, puis 18 s de calcul en arrière-plan ; 1,8 Go de mémoire.
- **Détail réel, en plein soleil** (6 images brutes, morceaux de 256 pixels recalés deux à deux, ceux qui n'ont pas bougé écartés pour
  ne pas compter le bruit fixe) : part commune à deux images 38 % entre 0,20 et 0,25 cycle par pixel, 20 % entre 0,25 et 0,30, 8 %
  entre 0,30 et 0,35, 2 % au-delà. Le 50 Mpx s'arrête à 0,25 : il reste un peu de détail après, sous le bruit d'une seule image.
  Les mesures précédentes, en intérieur sombre, ne le montraient pas.
- **Limites** : le gain sur le 50 Mpx de l'appli n'a pas été comparé sur une même scène ; rien à gagner en faible lumière.

## Balance des blancs dehors (30 déc. 2026)

libcamera 0053. Jusque-là, la moyenne de l'image devait être grise. Dehors, avec beaucoup de ciel, l'ultra grand-angle retirait du
bleu : sur des cailloux gris, 221/226/198 en R/V/B, contre 208/212/221 sur la principale au même moment (un peu trop bleu).

- Seules comptent les couleurs qu'un blanc ou un gris peut avoir à la lumière du jour, près de la ligne des lumières du capteur
  (`bps-ccm.bin`), entre 4300 et 8000 K environ. S'il n'y en a pas : 5500 K, qui pèse toujours 10 % de l'image.
- Choix par l'indice de luminosité (temps de pose × gain) : jour sous 220, moyenne grise au-dessus de 300, mélange entre les deux.
- Calcul rejoué sur la paire de photos : 5554 K et 5626 K pour les deux caméras, sans lien entre elles.
- Sur le téléphone, forte lumière simulée (`LIBCAMERA_QCOM_BPS_BRIGHTNESS=110`) : stable en 5 à 6 corrections, sans oscillation. En
  intérieur, rien ne change. Pas encore vu dehors.

Photos 200 Mpx prises dehors à la main, avec une seule image brute : calage de 97 à 99 %, à peine plus nettes que la photo de 12 Mpx agrandie.

## Photo 50 Mpx : couleurs roses sur les textures fines (30 déc. 2026)

Le mode 8192 × 6144 du HP1 (`mode1`) sort en Bayer : le capteur convertit lui-même ses blocs de couleur, et se trompe sur les
textures fines. En plein soleil, terre et herbe virent au violet : bleu à 121 au lieu de 68 sur la même zone en 12 et en 200 Mpx.

- Depuis `plasma-camera-diting` 61, le 50 Mpx vient de trois images brutes à pleine résolution, comme le 200 Mpx, réduites de moitié.
  Environ 20 s de calcul en arrière-plan au lieu de 3.
- Jusqu'à un gain de 16. Au-delà, l'ancien mode sert encore : le rose y reste possible. Sans assez de mémoire (troisième photo
  de suite), photo de 12 Mpx et message.
- Le zoom 2× (`mode10`) et la 8K (`mode9`) regroupent aussi les pixels par 2 × 2 : à vérifier en plein soleil.

## Consommation au repos (patch `0964`)

Les horloges du BPS et de l'IPE et la bande passante réservée par l'ICP restaient actives en permanence, caméra
fermée. Le pilote les arrête maintenant quand plus personne n'a ouvert leurs nœuds vidéo. Les domaines
d'alimentation restent allumés et le firmware continue de tourner : rien à réinitialiser.

Mesures sur batterie, écran éteint, le 2 janv. 2027 (médianes, quatre alternances) : 691 mW sans, **639 mW** avec.
Décharger tout le module gagnait 73 mW. Le reste vient sans doute de l'ICP et des domaines d'alimentation : couper
aussi ces derniers demanderait de préparer le firmware. Cinq ouvertures de la caméra réussies à 60 i/s.

### Écran verrouillé, écran éteint

Le lecteur de musique de l'écran verrouillé fait défiler en boucle un titre trop long,
même en pause et écran éteint (lecteurs du PC vus par KDE Connect, par exemple).
`plasma-mobile-diting-addons` 0.1.0-2 masque ce lecteur tant que l'écran est éteint,
par un hook pacman réappliqué à chaque mise à jour de `plasma-mobile`.

**0.1.0-3 le décharge au lieu de le masquer** : avec 0.1.0-2, le vrai verrou s'animait encore (2 à 3 %, 65 réveils/s) après un
verrouillage automatique et des veilles, pour une raison inconnue. Copie de test, vraie extinction : 0 réveil/s. À vérifier sur
le vrai verrou. Le même lecteur s'anime aussi dans `plasmashell`, où il est compilé : non corrigé.

Copie de test hors écran, extinction simulée : 4,65 % d'un cœur et 126 réveils/s avant,
0,35 % et 4 réveils/s après ; le lecteur revient quand l'écran se rallume.
Vrai verrouillage, sur batterie, écran éteint : 3,1 % et 65 réveils/s avant, 0,35 % et 4 réveils/s après.
Puissance médiane sur deux minutes, une seule mesure de chaque : 388 mW avant, 346 mW après.

## Veille (suspend)

Premiers essais le 2 janv. 2027 : le téléphone s'endort (`deep`) et se réveille, alarme RTC comprise.

- **Images vertes après une veille** : le domaine d'alimentation de la caméra est coupé, le firmware de l'ICP est perdu
  et chaque commande expire (`HFI command 0x1010008 timed out`). Patch `0965` : firmware arrêté avant la
  veille, relancé à la première ouverture (2,6 s au lieu de 1,4 s). Après 63 s de veille, trois ouvertures normales à 60 i/s.
  Le rechargement passe par une tâche à part : lancé depuis `open()`, il dépasse la limite de 40 liens symboliques (`-ELOOP`).
  Pas encore essayé : caméra ouverte pendant la veille.
- `cxsd` reste à 0 même avec l'ICP, ses horloges et sa bande passante arrêtés : autre chose retient la puce.
- **Aucun gain mesuré** : 10 min éveillé écran éteint, compteur de batterie 3396 -> 3375 mAh ; 10 min de veille
  (3 veilles), 3375 -> 3349. Le compteur se met à jour avec retard : l'écart n'est pas significatif.
- `aosd`, `cxsd` et `ddr` restent à 0 dans `/sys/kernel/debug/qcom_stats` : seuls les processeurs s'arrêtent.
- Une erreur de liaison UFS corrigée par le noyau, au quatrième réveil d'une série de quatre.
- Pour un essai, bloquer `diting-resuspend` (`systemctl mask --runtime`) : il rendort le téléphone après 20 s.

### Ce qui retient le sommeil profond (diagnostic du 2 janv. 2027, téléphone éveillé, écran éteint)

- **CAMSS** : `acb7000.isp` actif depuis le démarrage, caméra fermée, avec 2 Gio/s réservés. Son compteur d'usage est à 0,
  mais il a un enfant actif : l'ICP, que notre pilote allume au chargement (`child-1` dans la trace `rpm`).
  En veille, `0965` et `pm_runtime_force_suspend` le relâchent ; éveillé, il coûte toujours.
- **Affichage** : `ae00000.display-subsystem` est suspendu, mais ses quatre horloges (AHB, HF, SF, MDP) restent comptées
  une fois de trop. Origine inconnue ; à relire juste après un démarrage, avant toute veille.
- **PCIe (Wi-Fi)** : `dw_pcie_suspend_noirq()` ne coupe le lien que si la puce Wi-Fi est en D3hot. Sinon horloges, domaine
  et une petite bande passante restent demandés pendant la veille. Suspect principal, à confirmer.
- Le sommeil du groupe de processeurs le plus profond (`S1`) ne sert que pendant la veille : 5 fois, jamais au repos.
- ADSP, SLPI et modem dorment bien de leur côté ; le CDSP est arrêté.
- Seule une trace `rpmh` pendant une vraie veille dira quelles demandes restent au moment de s'endormir.

### Ce qui reste demandé au moment de s'endormir (deux veilles, 2 janv. 2027)

Traces `clk` et `rpmh` jusqu'à `machine_suspend` : CX, MX, MMCX et MXC demandés à 0 ; USB, UFS, affichage et caméra coupés.
Seules restent les horloges de PCIe 0 (`gcc_pcie_0_*`, `gcc_aggre_noc_pcie_*`, `gcc_ddrss_pcie_sf_tbu_clk`) et `bi_tcxo`.
Identique sans `ath11k_pci` : `dw_pcie_suspend_noirq()` juge que le lien ne peut pas passer en D3cold. Les deux ports
annoncent pourtant PME en D3cold. À voir : l'état (`current_state`) du port racine à ce moment-là.

### Couper la liaison PCIe (2 janv. 2027, module de test `tools/veille/pcieveille.c`)

- Cause du refus : le port racine annonce `HotPlug+` et `CONFIG_HOTPLUG_PCI_PCIE` est absent. `pci_bridge_d3_possible()`
  refuse donc le D3 (`bridge_d3=0`) et le port reste en D0. La puce Wi-Fi, elle, passe bien en D3hot.
- Coupure forcée (`force=1`) : lien arrêté puis revenu en Gen 2 x1, Wi-Fi reconnecté. `Timeout waiting for L2 entry`
  (LTSSM 0x12), sans conséquence vue.
- **`cxsd`, `aosd` et `ddr` restent à 0 malgré cette coupure** : elle est peut-être nécessaire, mais ne suffit pas.
  Horloges et votes restants non relevés pendant cet essai.

### Cause la plus probable : les interconnexions ne sont jamais « synchronisées »

Veille avec la liaison PCIe coupée et traces `clk`, `interconnect`, `rpmh` : plus aucune horloge (`bi_tcxo` compris), CX, MX,
MMCX et MXC à 0, mais MC0, MM0 et SH0 gardent des votes élevés. Ce sont les bandes passantes laissées par le programme de
démarrage (`init_avg`, `init_peak`) : le noyau les garde comme plancher, pour tous les fournisseurs, tant que `synced_state` est faux.

Un seul périphérique bloque : `1dfa000.crypto` (moteur de chiffrement), décrit dans le device tree mais sans pilote
(`sync_state() pending due to 1dfa000.crypto`). Le plancher vaut donc aussi téléphone éveillé.

À faire avec prudence : le relâchement forcé (`force-timeout`) a déjà fait décrocher l'UFS et figé le téléphone, même avec les
tensions ajoutées par `0937` (voir [noyau.md](noyau.md)). `rpmhpd` est synchronisé aujourd'hui sans erreur UFS ; restent en
attente `gcc`, `gpucc` (à cause de `3d6a000.gmu`), `mc_virt` et `aggre2` (à cause de `1dfa000.crypto`). Prochain essai : relâcher
les interconnexions seules, avec une réservation de sécurité pour l'UFS.

### Relâcher les interconnexions (2 janv. 2027, module de test `tools/veille/iccrelache.c`)

Le module prend la place du pilote de `1dfa000.crypto` et réserve d'abord 2 915 200 et 819 200 (kB/s) pour l'UFS.
`mc_virt` et `aggre2` passent à l'état synchronisé, et les bandes passantes du démarrage tombent à 0 ou aux vraies demandes.

- **UFS : 0 erreur** en 3 min 15, lectures régulières comprises, puis 900 Mo lus (675 à 919 Mo/s) et 200 Mo écrits. `gcc` et
  `gpucc` restent en attente (`3d6a000.gmu`) : ils n'ont pas été relâchés.
- Éveillé, écran éteint : 597 mW avant, 556 mW après (une mesure de 80 s de chaque, à confirmer). Une seconde mesure après
  est à écarter : l'écran s'était allumé.
- La réserve vaut aussi en veille, et l'UFS n'a pas été essayé sans elle. Veille pas encore essayée dans cet état.

### Sommeil profond atteint (2 janv. 2027)

Avec les deux modules de test (`iccrelache.c`, réserve UFS à 0 pendant la veille ; `pcieveille.c force=1`), une minute de veille
en deux fois, écran éteint, sur batterie :

| Compteur | Entrées | Durée, sur 51,6 s de sommeil |
|---|---|---|
| `cxsd` | 87 | 50,1 s (97 %) |
| `ddr` | 87 | 50,2 s (97 %) |
| `aosd` | 3173 | 42,5 s (82 %) |

- UFS : 0 erreur aux trois réveils. Wi-Fi reconnecté.
- Les deux corrections étaient actives ensemble ; `force=1` seul ne suffisait pas.
- Deux réveils par `msmgpio 96` (`0000:00:00.0:wakeup`, la ligne WAKE# du Wi-Fi), après 30 et 22 s.
- Un premier essai n'a dormi que 10 ms (`apss`), sans rien compter.
- Consommation pas encore mesurée dans cet état.

À faire pour le rendre permanent : pilote ou nœud désactivé pour `1dfa000.crypto`, D3 du port PCIe autorisé, réserve UFS à
régler, réveils du Wi-Fi.

### Mesure sur batterie avec le sommeil profond (2 janv. 2027, 10 min de chaque)

- Éveillé, écran éteint : 53 mAh en 606 s au compteur, mais médiane mesurée de 692 mW (soit environ 29 mAh) ; baloo, l'écran
  verrouillé (3 %) et `plasmashell` (3 %) tournaient.
- Veille : 12 mAh en 603 s (7 veilles). Une minute après le réveil, 11 mAh de plus : surtout le retard du compteur. La veille a
  donc pris entre 12 et 20 mAh environ. Trop court pour un chiffre fiable, refaire sur une heure.
- Endormi 579 s, `cxsd` 562 s (97 %), `aosd` 475 s (82 %).
- 5 réveils par WAKE# du Wi-Fi, 1 par le bouton d'alimentation, 1 par l'alarme.
- UFS : 0 erreur après 7 réveils et environ 35 min dans cet état.
