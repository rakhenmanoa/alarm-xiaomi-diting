# Pièges rencontrés — alarm-diting

Problèmes rencontrés pendant le portage et leurs contournements, par ordre d'apparition.
Retour au [README principal](../README.md).

## Pièges rencontrés

- **pacman 7 sous qemu-user ou sans Landlock** : « restricting filesystem access failed ». Ajoutez
  `DisableSandbox` dans `[options]` de `pacman.conf`. Le noyau `-5` active Landlock.
- **`diting-boot-successful` en échec** (« bad partition entry CRC ») : sur cette unité, la table
  GPT de secours de `sde` n'est pas mise à jour correctement par le bootloader. Revu le 24 déc. 2026
  après `fastboot flash boot_a`. `sudo diting-reparer-gpt` montre l'état sans rien écrire,
  `sudo diting-reparer-gpt --reparer` reconstruit la table de secours depuis la principale (refus si
  elles diffèrent ailleurs que dans les indicateurs des slots), puis relancer le service. **Sans ce service, le slot devient inutilisable après
  7 démarrages.**
- **`linux-firmware` d'ALARM sans `linux-firmware-qcom`** : il faut l'installer, sinon
  `a730_sqe.fw` manque et le GPU ne démarre pas.
- **Audio** : le profil UCM d'origine ne passe pas avec PipeWire 1.6 (capture non routée → profil HiFi rejeté) et mélange gauche/droite sur les deux amplis ; corrigé par `pkgbuilds/diting-device/ucm-diting.py`.
- **Micros** : bruit blanc même ADC coupés, car les ports 1 et 2 du codec WCD938x (ADC1 et ADC4) partageaient le port maître SoundWire 1 et émettaient dans la même case. Le patch noyau `0903` envoie le port 2 du codec sur le port maître 2, et chaque port sur sa propre lane comme Android (`qcom,swr-tx-port-params` de l'overlay diting du `dtbo`, cas du bus à 9,6 MHz) : port 1 sur la lane 1, port 2 sur la lane 2, décalage 0. Une première version mettait les deux ports sur la lane 1 (décalages 0 et 1) : souffle à certains démarrages. L'ADC4 arrive alors sur `SWR_MIC5`, qu'utilise l'UCM, et la route DAPM suit (`TX SWR_INPUT5`), sinon l'ADC4 et MIC BIAS4 restent éteints. Test sans recompiler, sur `/boot/dtbs/qcom/sm8475-xiaomi-diting.dtb` : `fdtput -t u <dtb> /soc@0/soundwire@33b0000/codec@0,3 qcom,tx-port-mapping 1 2 3 4`, `fdtput -t bu <dtb> /soc@0/soundwire@33b0000 qcom,ports-lane-control 1 2 0 0`, `fdtput -t bu <dtb> /soc@0/soundwire@33b0000 qcom,ports-offset1 0 0 1 1`, `fdtput -t s <dtb> /sound audio-routing "AMIC1" "MIC BIAS1" "AMIC5" "MIC BIAS4" "TX SWR_INPUT0" "ADC1_OUTPUT" "TX SWR_INPUT5" "ADC4_OUTPUT"`, puis `mkinitcpio -P` et `diting-install-bootimg`.
- **Test du micro de Plasma** : plasma-settings plantait (`abort` dans `pa_stream_unref`, flux libéré deux fois par `microphonetest.cpp` de plasma-pa) ; évité par la latence minimale de `diting-device`. Le test reste peu fiable (niveau, hachures) : vérifier le micro avec l'enregistreur de Plasma Mobile (voir `audio/README.md`).
- **Modem** : ModemManager 1.24.2 plante toutes les 20 à 30 s (SIGSEGV dans `mm-netlink.c`), la 4G coupe ; recompiler avec le correctif officiel, voir `pkgbuilds/modemmanager-fix/`.
- **Données mobiles** : enregistré en 4G mais `cm error: no-service` à chaque connexion ; ModemManager laisse le client data sur l'abonnement `any` et le modem multi-SIM vise le mauvais. Le patch `0002` de `pkgbuilds/modemmanager-fix/` le lie à l'abonnement primaire. Ajouter `IgnorePkg = modemmanager libmm-glib` dans `/etc/pacman.conf`.
- **Wi-Fi** : l'économie d'énergie était désactivée parce que le Wi-Fi coupait ; elle est maintenant activée (`60-diting-wifi-powersave.conf`, `wifi.powersave = 3`) car elle économise environ 40 mA au repos (156 → 114 mA, mesure du 2026-11-15). Si les coupures reviennent, remettre `2`.
- **Bluetooth absent après le passage à U-Boot** : `bluetoothctl show` répond « No default controller available » alors que `dmesg` montre `hci0` initialisé, et `sudo btmgmt config` indique `missing options: public-address`. Le device tree de `/boot/dtbs`, que charge U-Boot, n'a pas l'adresse que `diting-mkbootimg` écrit dans celui de `vendor_boot`. Correction : `diting-device` 0.1.25-8 l'écrit aussi dans `/boot/dtbs` (hook de `mkinitcpio`), avant quoi on peut le faire à la main avec `fdtput` (vérifié sur le téléphone le 2026-12-25). Dépannage jusqu'au redémarrage : `sudo btmgmt public-addr "$(/usr/lib/diting/diting-bt-address)"`. L'adresse dépend de `/etc/machine-id`, ou de `/etc/diting/bt-address` s'il existe. Le noyau de secours et la recovery gardent leur copie du device tree : les réenregistrer.
- **Arrêt long, 1 min 50 et plus, pas à chaque fois** : `diting-audiopd` (`adsprpcd`) ignorait la demande d'arrêt pendant 90 s, puis restait coincé dans le noyau, qui attend 10 s par session une réponse que l'ADSP ne donne pas (`fastrpc_invoke: TIMEOUT … handle=0x1`) ; `SIGKILL` n'y change rien. KSplash pouvait aussi attendre ses 90 s. `diting-device` 0.1.25-9 n'arrête plus l'audio PD à l'extinction (`SurviveFinalKillSignal=yes`, qui va dans `[Unit]`) et ramène le délai par défaut à 15 s. Arrêt rapide vérifié sur le téléphone le 2026-12-26 avec les mêmes réglages dans `/etc` ; son des appels pas encore revérifié. Pour chercher un autre coupable : `journalctl | grep "timed out"`.
- **Fluidité** : le GPU et les petits cœurs montaient trop tard en fréquence (interface saccadée) ; les minima (GPU 439 MHz, cœurs 1056 et 1113,6 MHz) sont maintenant le profil `balanced` du module `extra/platform-profile` (l'ancien `diting-perf.service` est retiré).
- **Tactile, coins du bas** : le firmware Goodix retient les touchers des coins du bas (environ 10 % de large, 10 % de haut) jusqu'au relâchement ; `&123` et Entrée du clavier répondaient en retard. Le premier octet du module 0x64 de la configuration commande cette retenue (trouvé par essais avec `libinput debug-events`) : `diting-touch-cmd grip off` le coupe. Il n'est pas conservé à la mise sous tension du contrôleur : `diting-touch.service` et le hook de veille le réappliquent, puis envoient le réglage d'Android (`mode 2`, commande 0x18, trame du pilote Xiaomi `goodix_9916`). Sauvegarder d'abord la configuration avec `diting-touch-cmd config-read`. Bus SPI du tactile à 1 MHz (patch `0900`), qui fonctionne bien ; Android utilise 12 MHz.
- **UFS qui décroche, téléphone figé** : avec `fw_devlink.sync_state=timeout`, le noyau relâche de force
  vers 20 s les votes laissés par le bootloader, et la liaison UFS accumule les erreurs (`dl_err`, `pa_err`,
  `ufshcd_err_handler`) quelques secondes après, en 7.2.10 comme en 7.4. Avec `strict` : 0 erreur. Le
  patch noyau `0938` impose `strict` ; `/proc/cmdline` affiche toujours `timeout`. Voir [noyau.md](noyau.md).
- **Plantages au hasard en 7.4** (`synchronous external abort`) : `fastrpc` donne maintenant tout le tas audio
  à l'ADSP dès le démarrage, alors que le DTS du diting le laissait prêter à Linux (`reusable`). Corrigé par
  le patch noyau `0941`. Voir [noyau.md](noyau.md).
- **Couleurs et exposition qui changent après une photo** : une photo reconfigure deux fois la caméra, et
  trois défauts se voyaient à ce moment, surtout en basse lumière (mesures du 2026-12-26, aperçu → photo →
  aperçu) :
  - macro (GC02M1) : redémarrée moins d'une seconde après l'arrêt, donc sans coupure d'alimentation, elle donne
    une image grise uniforme (3 fois sur 3, 0 sur 5 avec coupure). Corrigé par le patch noyau `0942` (7.4-11),
    vérifié sur le téléphone : 0 image grise en 3 séries de 5 configurations ;
  - frontale et macro (ISP logiciel) : la limite d'exposition était relue avec l'allongement de trame (VBLANK) du flux
    précédent, et la photo passait de 50 à 33 ms à la 4e image. libcamera `0031` ;
  - principale (S5KHP1, BPS) : VBLANK et exposition envoyés ensemble, l'exposition était bornée à l'ancienne
    limite (2584 lignes au lieu de 5190) et l'aperçu restait sombre. libcamera `0032`.
- **Aperçu de la caméra en retard** : l'ISP n'y est pour rien (BPS et IPE tiennent 60 et 30 i/s sans image perdue). La
  conversion en RVB de plasma-camera prenait 71 % d'un cœur, sur un petit cœur en profil `low-power`, et les images en
  retard étaient toutes affichées. Patch 0008 : conversion vectorisée hors des petits cœurs (18 % à 60 i/s), seule la
  dernière image est affichée. Ne pas passer le NV12 directement à Qt (6.12) : son shader inverse les coefficients
  rouge et bleu du BT.601 pleine plage.
- **Vibreur** : aucun pilote mainline pour le bloc haptique haute tension du PM8350B ; le patch noyau `0904` ajoute un pilote minimal (vibration constante, ff-memless, séquence du pilote `qcom-hv-haptics`, Vmax 2000 mV) et le nœud DT. Plasma Mobile vibre par feedbackd (`org.sigxcpu.Feedback.Haptic`) ; diting-device en dépend et installe la règle udev `90-diting-vibreur.rules` (`FEEDBACKD_TYPE=vibra`). Test : `diting-vibrate 300 100` ou `fbcli -e phone-incoming-call`. Pour tester sans recompiler le paquet : `extra/pm8350b-haptics/`.
- **PolicyKit** : sans règle, appels et USSD sont refusés à plasma-dialer ; diting-device installe `50-diting-modemmanager.rules` (groupe wheel).
- **Waydroid : « espace insuffisant » dans le Play Store**, stockage partagé jamais monté : le manifeste du vendor déclare le HAL OMX sans service, `mediaserver` l'attend sans fin. Correction par un overlay Waydroid, voir [waydroid-stockage-mediaserver.md](waydroid-stockage-mediaserver.md).
- **libssc** demande `gobject-introspection`, et **libcamera** a besoin de `-Dwerror=false` avec
  GCC 16.
- Après un échec de `makepkg`, relancez avec **`-C`** : les fichiers créés par les patches restent
  sinon dans `src/`.

## Commandes de plasma-camera qui semblent ne pas répondre

Ce n'était pas le rendu : 5 ms par image sur le GPU à sa fréquence minimale
(`QSG_RENDER_TIMING=1`), sur un écran virtuel. Les causes trouvées :

- la molette d'exposition envoyait sa valeur au premier contact, et partait
  de -2 : remplacée par un curseur qui part de la valeur de la caméra ;
- un changement d'exposition passait pour un changement de scène et lançait
  une recherche de mise au point ;
- la protection des hautes lumières annulait une correction négative ;
- une fenêtre de mise au point identique ne relance pas de recherche : l'appli
  la change d'un rien quand on retouche le même point ;
- le bouton de zoom disparaissait pendant le calcul d'une photo : la demande
  est maintenant gardée et appliquée après.

## plasma-camera : revue du code (version 19, libcamera 50)

- Ne rien faire de long dans le fil de l'interface : rotation, JPEG de 12 Mpx et vignette le bloquaient environ une
  demi-seconde, et les images de l'aperçu (12 Mo chacune) s'accumulaient pendant ce temps.
- L'orientation et la date se prennent au déclenchement : la photo n'arrive que 2 à 3 s plus tard.
- Les réglages changés pendant une photo attendent sa fin (`m_heldSettings`).
- Une photo attend la fin d'une recherche de mise au point (`AfState`), 1,5 s au plus : elle recommence sans cesse
  tant que le téléphone bouge.
- `Settings::load` repart de zéro : les commandes d'une caméra restaient proposées pour la suivante.

## Deux flux du BPS en même temps

- Chaque flux a son propre contexte V4L2, donc sa session dans le firmware : les paramètres doivent être envoyés aux deux.
- Les boucles d'exposition et de mise au point ne suivent que le premier flux, sinon elles bougent pendant la rafale
  (et la mesure de netteté change avec la taille de l'image).
- Ne pas laisser le second flux avec une seule demande en attente : la caméra saute alors une image sur deux.

## Photo et zoom lents : le démarrage du capteur

- 0,85 s entre le démarrage du flux et la première image du HP1, dont 0,6 s à écrire la table « init » par I2C. Le patch
  noyau `0946` ne l'écrit qu'à la mise sous tension (le capteur reste alimenté 1 s après l'arrêt). Les tables 12 Mpx
  chargent aussi 12 Ko de code (≈ 0,3 s), gardés de la même façon ; même chose pour la frontale (`0947`). Se mesure dans le
  journal de plasma-camera (« Photo image N at … ms »).
- L'aperçu du HP1 reste sur le mode 1080p à 60 i/s : le mode 12 Mpx s'arrête à 30 i/s, avec 30 ms de retard en plus.
  Réglage « Viewfinder » de l'appli pour avoir le cadre exact et la photo sans redémarrage.
- Module compilé à part : `make KERNELRELEASE=7.4.0-diting …`, sinon le vermagic finit par `-dirty` et il est refusé.
