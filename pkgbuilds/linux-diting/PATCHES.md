# Patches locaux (09xx)

Appliqués après la série diting-ubuntu par `apply-series.sh`, dans l'ordre des numéros.

- **0900** : variante d'écran tactile Goodix GT9916 (au lieu du ST FTM5)
- **0901** : écran « 42 02 0a » (choisi d'après le panneau signalé par le bootloader)
- **0902** : option msm.dsc_slice_per_pkt (la 42 02 0a veut les 2 tranches DSC par paquet)
- **0903** : micros : ports SoundWire TX séparés (sinon ADC1 et ADC4 se brouillent)
- **0904** : vibreur : pilote minimal du bloc haptique du PM8350B (+ nœud DT)
- **0905** : caméras frontale (IMX596) et macro (GC02M1) : pilotes + device tree
- **0906** : device tree de ces deux caméras
- **0907** : caméra principale : gain analogique 64x dans les modes regroupés
- **0908** : mode 50 MP du S5KHP1 (8192 de large, limite CAMSS 8191), sans le mode 200 MP
- **0910** : SLPI : IRQ handover coupée une fois le handover fait (backport Linux 7.3) ; sinon chaque échantillon d'un capteur ouvert la redéclenche (~10/s)
- **0911** : HP1 : exposition gardée d'un mode à l'autre (aperçu -> photo 50 MP)
- **0912** : flash arrière : LED unique sur le canal 0 du PM8350C (lampe torche Plasma)
- **0913** : émetteur infrarouge : LED sur la ligne MOSI de SPI13 (ir-spi, /dev/lirc0)
- **0914** : thermistances de la carte (ADC7 / ADC-TM du PMK8350) et zones thermiques
- **0915** : connecteur USB-C sous pmic-glink : rôle hôte (OTG) par UCSI
- **0916** : luminosité : courbe réglable (plancher bl_min_dbv, courbure bl_courbe)
- **0917** : HBM optionnel (bl_hbm=1 : haut du curseur jusqu'à DBV 4095)
- **0918** : QSEECOM : applis TrustZone « à l'ancienne » (appli d'empreintes Goodix), rétroportage de samcday/linux wip/sargo-fingerprint
- **0919** : qcomtee : zones partagées de plus de 4 Mo prises dans la réserve CMA
- **0920** : qseecom : rendre la requête (statut de gfdit à l'octet 28)
- **0922** : empreintes : L1C, L7C et L11C (alimentations du capteur Goodix) toujours allumées
- **0923** : dalle 42 02 0a : HBM local sous le capteur d'empreintes (fichier local_hbm)
- **0924** : dalle : verrou sur les accès DSI (luminosité pendant l'init), contrôle du power mode
- **0925** : dalle : ligne ESD (TLMM 116) avec relance, dimming, luminosité après la 1re image
- **0926** : GPU : chemin interconnect gfx-mem et opp-peak-kBps (le GPU vote la bande passante DDR)
- **0927** : moniteurs de bande passante CPU→LLCC et LLCC→DDR (la DDR monte avec le trafic)
- **0928** : capacité et modèle d'énergie des cœurs (ordonnanceur énergétique EAS)
- **0929** : votes DDR/LLCC/L3 des CPU et fournisseur EPSS L3 (voir cpu/README.md)
- **0930** : zone MTE de 512 Mio inutilisée rendue à Linux (voir ram/README.md)
- **0931** : classe platform profile sélectionnable (module extra/platform-profile)
- **0932** : platform profile sans ACPI actif (démarrage par device tree)
- **0933** : pilote des profils de consommation du diting (voir extra/platform-profile)
- **0934** : pilote ICP de l'ISP matériel et son nœud device tree, désactivé (voir docs/isp-materiel.md)
- **0935** : nœud device tree de l'ICP (voir 0934)
- **0936** : canal virtuel n sur la sortie RDI n du CSID (données de phase du S5KHP1 sur VC 1)
- **0937** : l'UFS demande lui-même les tensions CX et MX (niveaux du pilote Android gcc-waipio) ; sans l'écran pour les maintenir, la liaison décrochait à pleine vitesse
