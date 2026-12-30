# Caméra et ISP matériel — état détaillé

Suivi de la caméra du Xiaomi 12T Pro (`diting`) sous Linux : capteurs, ISP logiciel de libcamera,
ISP matériel Qualcomm (Titan 680 : ICP, BPS, IPE). Mis à jour le 30 déc. 2026.
Retour au [scoreboard général](../../scoreboard.md) · détails techniques :
[isp-materiel.md](../../docs/isp-materiel.md), [isp-pilote.md](../../docs/isp-pilote.md),
reprise du travail : [isp-reprise.md](../../docs/isp-reprise.md).

✅ fonctionne · 🟡 partiel ou à améliorer · ❌ ne fonctionne pas · ⬜ pas encore commencé

## Capteurs

| Élément | État | Détails |
|---|:---:|---|
| Principale HP1 (S5KHP1, 200 Mpx) | ✅ | modes 1920 × 1080 (≈ 120 i/s), 4096 × 2304, 4096 × 3072 (30 i/s), 8192 × 6144 ; GBRG, noir à 64 (mesuré sur image noire) |
| OIS | ✅ | piloté par le SLPI (`ois_manager`), démarré par `plasma-camera-diting` 0024 (docs/isp-materiel.md) |
| Démarrage automatique du BPS | ✅ | module et nœud DT dans le paquet `linux-diting` (7.4-8, patch `0939`), service `camera-icp`, BPS par défaut pour les caméras qui ont un bloc (patch libcamera 0026) ; vérifié : plasma-camera depuis le menu, frontale sur l'ISP logiciel |
| Matrice de couleurs selon l'éclairage | ✅ | table `bps-ccm.bin` (`bps-ccm-table.py`, matrices CC 1.3 du fichier de réglage, indice 195-650 × 2300-7500 K), température estimée sur le lieu des corps noirs (patch libcamera 0025) ; vérifié : 4100-4400 K en intérieur éclairé par la fenêtre |
| Photo 12 Mpx (BPS) | ✅ | aperçu 1920 × 1080, photo 4096 × 3072 (StillCapture), pose et gain total conservés entre les modes (patch libcamera 0024) |
| Courbe de tons et saturation | ✅ | sRGB, noir écrasé 2,5, contraste 0,25, saturation 1,2 (`bps-gamma.py`, `bps-bloc.py --gamma --saturation`) ; balance des blancs sur la courbe du bloc (patch libcamera 0023) |
| Exposition et gain en cours de flux | ✅ | appliqués dans tous les modes essayés ; en 1920 × 1080 (mode 120 i/s, pose limitée à 8 ms), la boucle du BPS peut allonger la trame jusqu'à 60 i/s par défaut (`LIBCAMERA_QCOM_BPS_MIN_FPS`, patch libcamera 0021) |
| Autofocus à détection de phase (PDAF) | ✅ | aperçu 1080p (mode 4096 × 2304 à 60 i/s), 12 Mpx et zoom 2× du capteur ; noyau 0951-0952, libcamera 0041 : 50 à 70 ms après une touche au lieu de 200 à 700, sans balayage ; en pièce sombre, la phase approche et le contraste finit (220 à 350 ms) |
| Correction d'exposition (réglette) | ✅ | les quatre caméras, aperçu et photos, y compris dans le noir (libcamera 0042, 0044) |
| Stabilisation optique (OIS) | ✅ | mouvement de l'image divisé par 4,5 en main (28 déc. 2026) ; dans plasma-camera seulement ; mode vidéo à choisir |
| Moteur de mise au point (AK7375) | ✅ | `focus_absolute` 0-1023, plus haut = plus proche ; ≈ 150 pour une pièce, plus bas pour le lointain |
| Ultra grand-angle (S5K4H7) | 🟡 | 3264 × 2448 et 3264 × 1836, GBRG ; BPS avec ses propres fichiers (ombrage, débruitage, matrices du fichier de réglage du S5K4H7, patch libcamera 0029) : à essayer sur le téléphone |
| Frontale (IMX596), macro (GC02M1) | ✅ | ISP logiciel, 30 i/s ; 60 i/s en vidéo 1080p pour la frontale |
| Numéro de caméra dans libcamera | ⚠️ | change à chaque démarrage : `cam -l \| grep i2c-bus@1/camera@10` pour le HP1 |

## ISP logiciel (libcamera, chemin par défaut)

| Fonction | État | Détails |
|---|:---:|---|
| Aperçu et photo dans plasma-camera | ✅ | aperçu 12 Mpx, photo 50 Mpx (patches 0005-0016) |
| Exposition, balance des blancs | ✅ | IPA `simple`, réglages de contraste et saturation |
| Autofocus par contraste | 🟡 | recherche locale, choix du sujet au toucher ; réglette manuelle de secours |
| Dématriçage et netteté | ✅ | sur le GPU (Malvar-He-Cutler) |

## ISP matériel : firmware et pilote noyau

| Élément | État | Détails |
|---|:---:|---|
| ICP (processeur de contrôle) | ✅ | firmware `CAMERA_ICP` de la sauvegarde HyperOS, HFI prêt ; module `qcom-camss-icp` (patch 0934, nœud DT 0935, activé par 0939) |
| Session BPS (création, CONFIG_IO, FRAME_PROCESS) | ✅ | structures lues dans le DWARF du firmware |
| Pilote V4L2 mémoire à mémoire | ✅ | `/dev/video18`, RAW10 compacté → NV12 ; périphérique média `qcom-camss-bps` pour libcamera |
| Paramètres par taille | ✅ | `/lib/firmware/bps-params-LxH.bin` chargé au changement de format, sinon `bps-params.bin` ; contrôle `bps_parameters` pour les envoyer à chaque image |
| Tampons d'image | ✅ | région « io 1 » du firmware (0x10c00000-0xe0000000) ; tampons CSI importés à leur taille exacte |
| Découpage en bandes | 🟡 | `libipebpsstriping.so` de CamX exécutée dans Unicorn (`bps-striping.py`) ; calculé pour 1920 × 1080, 3264 × 2448, 4096 × 3072 ; pas encore pour 8192 × 6144 ni à l'installation |
| Démarrage du module | 🟡 | réveiller la caméra (`cam`) juste avant `insmod` ; après un `rmmod`, le premier `insmod` échoue souvent (refaire) ; jamais de `rmmod` après « create handle: -110 » |
| Blocage du téléphone | ⚠️ | un blocage inexpliqué le 27 nov. (capture `cam` + nouveau module), non reproduit |

## ISP matériel : chaîne d'image du BPS

| Module | État | Détails |
|---|:---:|---|
| Soustraction du noir (BLS 1.2.1) | ✅ | noir 64, seuils à 0 ; agit après la balance des blancs |
| Balance des blancs (WB 2.0.1) | ✅ | gains G, B, R ; noir préservé (`--wb-noir`) ; récupération de canal **coupée** (`--iq 992,3`, sinon le vert copie le bleu) |
| Dématriçage (Demosaic 3.6.1) | ✅ | valeurs par défaut ; registres et interrupteurs décodés (`0x4968`, octets 492-512) |
| Matrice de couleurs (CC 1.3.1) | ✅ | matrices du fichier de réglage interpolées selon la température de couleur (`chromatix-cc13.py`) |
| Gamma (GLUT 1.5.1) | 🟡 | gamma 2,2 fixe, léger voile dans les noirs à vérifier |
| Conversion YUV (CST 1.2) | ✅ | BT.601 plage pleine, NV12 |
| Réduction du bruit (ABF 4.1.1) | ✅ | registres, table et octets relevés ; valeurs calculées par le code de CamX exécuté dans unicorn (`camx-abf.py`) depuis le réglage Xiaomi ; section `luts` du pilote ; essayé : bruit −6 à −14 % au réglage Xiaomi ; suit le gain du capteur dans libcamera (patch 0020, `bps-abf-LxH.bin`, 17 réglages de 1 à 256), vérifié sur le téléphone (gain 4 → 64 suivi image par image) ; 1920 × 1080 prêt (`bps-abf-1920x1080.bin`) |
| Pixels défectueux / PDAF (BPC-PDPC 3.1.1) | ➖ | inutile en 12 Mpx : sur image uniforme et image noire (`raw-defauts.py`), 4 pixels hors seuil sur 12,6 millions, aucun motif de pixels de phase ni pixel chaud ; le HP1 les corrige lui-même en mode regroupé. Format relevé (table 512 octets à 0x3008, registres 0x3068-0x30d8) pour les modes 50/200 Mpx |
| Ombrage de l'objectif (LSC 4.1.1) | ✅ | tables (DMI 0x3608, programme 5), 13 registres à 0x3668 et octets 444-488 de `BpsIQSettings` relevés ; `bps-lsc.py` depuis l'EEPROM, section `lsc` du bloc (version 2) ; découpage avec LSC calculé ; validé sur image uniforme : coins de 0,3 à 0,8 du centre, teinte des coins corrigée ; en service en 4096 × 3072 ; 1920 × 1080 prêt (`--champ` : recadrage 16:9 du mode) |
| Mappage de tons (GTM, LTM) | ⬜ | |
| Sorties réduites DS4 / DS16 | ⬜ | pour un aperçu léger depuis le 12 Mpx, comme sous Android |
| Statistiques matérielles (BG, BHIST) | ⬜ | pour remplacer la mesure sur l'image sortie |
| IPE (débruitage, netteté, mise à l'échelle) | 🟡 | nœud V4L2 `qcom-camss-ipe` (26 déc. 2026), copie et réduction : 12 Mpx -> 1440 × 1080 en ≈ 11 ms ; aperçu réduit dans libcamera (`libcamera-diting` 0.7.0-41) ; dans le paquet noyau depuis 7.4-11 (patch `0943`) ; ni netteté ni débruitage |
| JPEG matériel | ⬜ | |

## ISP matériel dans libcamera (par défaut, `LIBCAMERA_QCOM_BPS=0` pour le couper)

| Fonction | État | Détails |
|---|:---:|---|
| BPS comme convertisseur du gestionnaire `simple` | ✅ | patch 0017 ; par défaut pour les caméras qui ont un bloc (patch 0026) |
| HP1 en 12 Mpx à 30 i/s | ✅ | `cam … role=viewfinder,pixelformat=NV12,width=4096,height=3072` |
| Exposition automatique | ✅ | patch 0018 : mesure de l'image sortie, exposition puis gain ; trame allongée en basse lumière (0021, 60 i/s mini en 1080p) ; hautes lumières préservées (0028 : plus de 4 % de l'image ≥ 245 → plus sombre tant que la moyenne reste > 80, `LIBCAMERA_QCOM_BPS_AE_CLIP`) |
| Balance des blancs automatique | ✅ | patch 0019 : moyenne grise en intérieur, lumière du jour dehors (0053, 30 déc. 2026), gains réécrits dans le bloc et renvoyés au pilote ; sur la courbe de tons du bloc, pas amortis (0023) |
| Matrice selon la température de couleur | ✅ | patch 0025, table `bps-ccm.bin` |
| Autofocus | ✅ | contraste (0022, 0027) : montée depuis la position actuelle par pas de 1/12 de la course (doubles tant que tout est flou), vers l'infini d'abord, sommet d'une gaussienne, vérification de l'autre côté après une butée ; 130 à 900 ms, médiane ≈ 400 ms (avant : 1,5 à 2,5 s) ; nouvelle mise au point sur changement de cadrage (miniature 16 × 12, 15 %, `LIBCAMERA_QCOM_BPS_AF_SCENE`), nouvel essai 0,5 s après un échec ; `LIBCAMERA_QCOM_BPS_AF=0` le coupe |
| plasma-camera | ✅ | aperçu 1920 × 1080 (60 à 120 i/s selon la lumière), autofocus, photo 12 Mpx en JPEG qualité 100 (`plasma-camera-diting` pkgrel 6) |
| Photo pleine résolution | ✅ | 12 Mpx (patch 0024), 50 Mpx (0040, 27 déc. 2026) |
| Mode nuit : rafale fusionnée | 🟡 | `plasma-camera-diting` -7 (patch 0005) : 4 à 15 images selon la lumière, alignées par blocs de 64 pixels, moyennées sauf ce qui bouge, ombres remontées ; 15 images de 12 Mpx fusionnées en ≈ 1,4 s, prise ≈ 1,4 s ; rafale simulée : +4,4 dB à 8 images ; vérifié sur la frontale en pièce sombre, reste à juger sur les caméras arrière et à main levée |
| Nuit : poses longues | 🟡 | `plasma-camera-diting` 0022 et libcamera 0043 (28 déc. 2026) : poses jusqu'à 0,4 s et 3 s en tout selon le mouvement mesuré, bruit divisé par 2 à 3 téléphone posé, caméra principale et ultra grand-angle ; reste à essayer à la main et avec des sujets mobiles |
| HDR | 🟡 | `plasma-camera-diting` -9 (patch 0006), libcamera 0033 et 0034 : quand plus de 0,4 % de l'image est blanche, 3 images à -3 EV après la rafale, alignées et fondues dans les zones brûlées ; vérifié en contre-jour sur la principale et l'ultra grand-angle ; pas sur la frontale et la macro (ISP logiciel, sans `ExposureValue`) |

## Fonctions du matériel (fiche technique), à couvrir

Relevé des caractéristiques annoncées du module photo et du capteur (Xiaomi, Samsung), pour ne rien
oublier. Sources en bas de page.

| Fonction | État | Ce qu'il faudrait sous Linux |
|---|:---:|---|
| Regroupement de pixels HP1 (ChameleonCell : 16 en 1 → 12,5 Mpx, 4 en 1 → 50 Mpx, plein 200 Mpx) | 🟡 | 12,5 Mpx par l'ISP ; 50 (sans le rose du mode du capteur) et 200 Mpx par `plasma-camera-diting` 0040 (30 déc. 2026) : détail de quatre images brutes ajouté à la photo ordinaire ; bien plus fin que 12 Mpx au soleil, un peu plus que 50 selon la mesure |
| Zoom dans le capteur (recadrage 2×/4× sans perte, « in-sensor zoom ») | 🟡 | 2× ✅ sur la principale : `mode10`, patch noyau 0944, libcamera 0035 ; 4× pour les photos : noyau 0962, `plasma-camera-diting` 0040 (30 déc. 2026), presque pas plus fin que le 2× en intérieur, à juger en plein jour |
| HDR décalé (Staggered HDR, 3 expositions, 100 dB) | ⬜ | trames multiples par canaux virtuels CSI, fusion (BPS/IFE HDR ou logiciel) |
| Smart-ISO / Smart-ISO Pro (double gain de conversion) | ⬜ | registres du capteur ; Smart-ISO Pro = HDR vidéo par fusion des deux gains |
| Multi-échantillonnage (lectures multiples moyennées) | ⬜ | registres du capteur, basse lumière |
| Double Super PD (pixels de phase sous micro-lentilles) | ⬜ | voir PDAF plus haut ; en 12 Mpx, invisibles dans l'image (corrigés par le capteur) ; à revoir en 50/200 Mpx |
| Calibration du module (EEPROM P24C128F 16 Ko, `3-0051`, pilote `at24` déjà actif) | 🟡 | lue et décodée par `hp1-eeprom.py` (sommes de contrôle bonnes) : ombrage LSC 17 × 13 × 4 canaux, balance des blancs d'usine (module et référence), cartes de gain PDAF gauche/droite 17 × 13, blocs PDAF « PD01 » et « PDXT » ; LSC appliqué par le BPS ; reste à identifier les blocs 01, 02, 05, 06 |
| Composant inconnu à 0x59 sur le bus du HP1 (répond, sans pilote) | ⬜ | peut-être le contrôleur de l'OIS ; à identifier |
| Capteur de spectre de couleur / anti-scintillement | ⬜ | capteur d'ambiance annoncé (« colour spectrum sensor ») : aide pour la balance des blancs et le scintillement des éclairages ; à identifier |
| Flash double LED bicolore | 🟡 | une seule voie pilotée (patch `0912`) ; la seconde teinte manque |
| Ultra grand-angle, mise au point fixe (infini) ; macro, mise au point fixe (~4 cm) | ✅ | rien à piloter |
| Stabilisation électronique (EIS, gyroscope) | 🟡 | vidéos de l'ultra grand-angle (0034, 28 déc. 2026 : 10 % de recadrage, à juger en marchant) et viseur zoomé de la caméra principale (`plasma-camera-diting` 0023) : gyroscope à 416 Hz, tremblement divisé par 4 à 6 sur un enregistrement en main rejoué ; principale : stabilisation optique, l'électronique seulement au zoom ; frontale à faire |
| Vidéo 1080p et 4K, 30 et 60 i/s, son AAC | ✅ | `plasma-camera-diting` 0026, encodeur `qcom_iris` (noyau 0953, `encoder=1`) ; aucune image perdue ; caméra et zoom changeables en cours de vidéo (0027, taille fixe) ; zoom 2× du capteur en 4K à 30 i/s ; 4K sur la principale seulement |
| Anti-scintillement des lampes | ✅ | libcamera 0049, `plasma-camera-diting` 0033 (28 déc. 2026) : pose multiple de 10 ms (50 Hz) ou 8,3 ms (60 Hz), au choix dans les réglages ; bandes divisées par 2,4 sous une lampe à 100 Hz ; sans effet au ralenti ni en forte lumière (pose plus courte qu'une période) |
| Portrait (fond flou) | 🟡 | `plasma-camera-diting` 0032 (28 déc. 2026) : détourage par RobustVideoMatting avec OpenCV (0,5 s), flou en disque (0,15 s), force réglable, photo nette gardée à côté ; personnes seulement, flou sur la photo et non dans l'aperçu ; à juger sur de vrais portraits |
| Mode Pro : pose, sensibilité, balance des blancs, mise au point | ✅ | `plasma-camera-diting` 0031, libcamera 0048 (28 déc. 2026) ; chaque réglage seul, le reste automatique ; pose jusqu'à 0,4 s ; balance des blancs sur les deux caméras arrière à ISP matériel seulement ; sensibilité ISO approximative |
| Photo brute (DNG) avec la photo | ✅ | même patch ; 10 bits, quatre caméras, 12 Mpx au plus ; balance et matrice de couleurs incluses, ombrage de l'objectif non corrigé |
| Photos HEIF par l'encodeur du SoC | ✅ | `plasma-camera-diting` 0029 (28 déc. 2026), au choix dans les réglages, JPEG par défaut ; 12 Mpx : 2 Mo au lieu de 10, encodé en 0,1 s, ouvert en 0,45 s (JPEG 0,27 s) ; quatre caméras et 50 Mpx ; JPEG de secours sans encodeur |
| Vidéo 16:9, frontale, macro et ultra grand-angle | ✅ | `plasma-camera-diting` 0028, libcamera 0046 (28 déc. 2026) ; frontale 1080p et 1440p à 30 i/s, 1080p à 60 ; macro 1536 × 864 à 30 ; ultra grand-angle 1080p et 3200 × 1800 à 30 ; cadence tenue dans le noir, aucune image perdue |
| Vidéo 8K (7680 × 4320) à 30 i/s, HEVC | ✅ | 28 déc. 2026, mieux que les 24 i/s d'HyperOS ; noyau 0954 et 0955, `bps-params-7680x4320.bin` ; 1 384 images de suite sans perte ; mise au point par phase (libcamera 0045) |
| Ralentis 1080p à 120 et 240 i/s | ✅ | 28 déc. 2026 ; caméra principale, lus 4 et 8 fois plus lentement, sans son ; `plasma-camera-diting` 0030, libcamera 0047, noyau 0956 et 0957 ; 5 052 images en 21 s à 240 i/s, aucune perdue |
| Ralenti 720p à 480 i/s | ✅ | `mode8` du HP1 (centre de l'image) ; noyau 0958 et 0959, libcamera 0050, `plasma-camera-diting` 0038 (29 déc. 2026) |
| HDR10+ | 🟡 | HLG à la place : 4K à 30 i/s en HEVC 10 bits, caméra principale (`plasma-camera-diting` 0039, libcamera 0051, noyau 0960 et 0961, 29 déc. 2026) ; pas les métadonnées par image du HDR10+ |
| Ralenti jusqu'à 1920 i/s (résolution réduite) | ⬜ | sans doute interpolé ou mode capteur dédié, faible priorité |
| Photo RAW (DNG), formats HEIF/JPEG | ✅ | voir mode Pro et HEIF ; JPEG matériel non commencé |

Sources : [Xiaomi 12T Pro, fiche technique](https://www.mi.com/global/xiaomi-12t-pro/specs/),
[GSMArena, test du 12T Pro](https://m.gsmarena.com/xiaomi_12t_pro-review-2484.php),
[Samsung, ISOCELL HP1](https://news.samsung.com/global/isocell-hp1-resolution-redefined),
[GSMArena, fonctions du HP1](https://m.gsmarena.com/samsung_details_the_cutting_edge_features_of_its_200mp_isocell_hp1_sensor-news-51047.php).

## Outils (`tools/camera`)

| Outil | Rôle |
|---|---|
| `bps-params.py` | bloc de paramètres du pilote (IQ, registres, gamma, découpage) |
| `bps-striping.py` | découpage en bandes avec `libipebpsstriping.so` (Unicorn) |
| `bps-bls.py`, `bps-ccm.py`, `bps-gamma.py` | registres du noir, de la matrice, tables gamma |
| `chromatix-cc13.py` | matrices de couleurs du fichier de réglage, température de couleur depuis les gains |
| `raw10-phases.py` | moyennes des 4 positions Bayer d'une image RAW10 (noir, ordre, gains) |
| `raw10-to-bps.py` | recadrage et compactage d'une image brute pour le BPS |
| `hp1-eeprom.py` | décode l'EEPROM de calibration du HP1 (ombrage, balance des blancs, PDAF) |
| `raw-defauts.py` | repère dans une image brute les pixels défectueux et le motif des pixels de phase |
| `camx-abf.py` | réglages du débruitage calculés par CamX (unicorn) selon le gain |
| `bps-bloc.py` | décrit un bloc de paramètres ou y ajoute registres, octets, tables DMI, découpage |
| `bps-lsc.py` | tables, registres et réglages du module d'ombrage (LSC) depuis l'EEPROM |
| `dwarf_*.py`, `xtensa-dis.py`, `cdm-decode.py` | lecture du firmware de l'ICP et des programmes CDM |
| `camx-infos.py`, `chromatix_regs.py`, `dt-*.py` | fichiers de CamX, réglages, device tree Android |

Fichiers propriétaires, jamais dans le dépôt (sauvegarde HyperOS) : `libipebpsstriping.so`,
`camera.qcom.so`, `com.qti.tuned.diting_semco_s5khp1_wide.bin`, `CAMERA_ICP.elf`.

## Photo : écart avec HyperOS (27 déc. 2026, plasma-camera 23, libcamera 52)

| Fonction | État | Détails |
|---|:---:|---|
| Photo sans arrêter l'aperçu | ✅ | second flux 12 Mpx du BPS à côté de l'aperçu réduit par l'IPE (patch libcamera 0038) ; rafale de 4 à 8 images et HDR en 0,45 à 0,65 s (≈ 1,4 s avant) ; aperçu du HP1 en 4:3 à 30 i/s, même cadrage que la photo |
| Photos à la suite | ✅ | déclencheur libre dès la fin de la rafale, 3 photos en calcul au plus |
| Flash | ✅ | éteint, auto, allumé ; lampe pour régler l'exposition, puis éclair à 1 A pendant la rafale (`flash_strobe`, 0037, 29 déc. 2026) ; lampe seule en 50 Mpx |
| HDR | ✅ | quatre caméras ; `AeEnable` et `ExposureValue` ajoutés à l'ISP logiciel (patch libcamera 0039) ; vérifié sur la macro et les deux arrière, pas encore déclenché sur la frontale |
| Zoom 2×, mise au point tactile et manuelle | ✅ | |
| Netteté de l'IPE, 50 Mpx, zoom continu jusqu'à 10× | ✅ | 27 déc. 2026 |
| Autofocus à détection de phase | ✅ | aperçu, 12 Mpx et zoom 2× (27 déc. 2026) |
