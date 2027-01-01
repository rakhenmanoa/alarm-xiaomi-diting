# Charge de la batterie

Retour au [README principal](../README.md).

**État : pilote, service et appli marchent sur le téléphone (1er janv. 2027).** Limite à 60 % : charge arrêtée au
passage à 60 %, batterie à 0 mA ensuite. Service tué brutalement : la charge reprend, puis systemd le relance et la
limite revient. Pas encore essayés : les boutons au doigt avec la demande de mot de passe, la reprise 5 points plus
bas, le débranchement, la veille.

Le module est installé à la main dans `/usr/lib/modules/7.4.0-diting/updates/`. **À supprimer** (puis
`sudo depmod -a`) dès qu'un paquet `linux-diting` contenant le patch `0963` est installé : il masquerait celui du paquet.

Sur le diting, la charge est gérée par l'ADSP. Linux ne parle ni au chargeur ni aux pompes de charge : il
envoie des demandes au firmware (PMIC GLINK). Les pilotes de pompes publiés par Xiaomi (`ln8000`, `sc8551a`,
`bq27z561`) ne sont pas activés dans la configuration du diting (`diting_GKI.config`) : rien à porter de ce côté.

## Les demandes qui marchent

Sources : `drivers/power/supply/qti_battery_charger.c`, branche
[`bsp-diting-s-oss`](https://github.com/MiCode/Xiaomi_Kernel_OpenSource/tree/bsp-diting-s-oss), et le module
compilé d'HyperOS 2 (`vendor_dlkm` de la ROM OS2.0.204), désassemblé pour vérifier les numéros.

| Demande | N° | Fichier dans `/sys/class/power_supply/qcom-battmgr-bat/` |
|---|---|---|
| `BATT_CONSTANT_CURRENT` (codes `0x30` / `0x31`) | 12 | `constant_charge_current` en µA (`-1` : pas de limite) ; `charge_behaviour` = `inhibit-charge` le met à 0 |
| `XM_PROP_INPUT_SUSPEND` (`0x50` / `0x51`) | 37 | `charge_behaviour` = `force-discharge` |
| type de chargeur, charge rapide, puissance annoncée… | | `xiaomi/*`, lecture seule |

**Piège : les sources publiées datent d'Android 12 et la numérotation a changé depuis.** Les numéros sont
identiques jusqu'à 39. Deux propriétés ont été ajoutées en 40 et 41, d'autres plus haut : `APDO_MAX` est passé de
43 à 45, `FG1_FCC` de 120 à 124, `FG1_CYCLE` de 123 à 127. Avant d'en utiliser une autre, lire son numéro dans le
module d'HyperOS, pas dans les sources.

## Mesures (1er janv. 2027, batterie à 58 %, chargeur à 5 V, 1 A)

| Réglage | Courant de la batterie | Entrée USB |
|---|---|---|
| normal | +0,45 à +0,52 A | 1,0 A |
| `inhibit-charge` (courant à 0) | **0 mA** | 0,5 à 0,7 A : le chargeur alimente le téléphone |
| `constant_charge_current` à 0,2 A | +0,18 A | 0,7 à 0,85 A |
| `force-discharge` | −0,63 à −0,76 A | 0 A, `online` passe à 0 |

Chaque réglage agit en 3 à 6 secondes et s'annule complètement.

Sans effet constaté dans ces conditions, donc pas exposés : `BATT_CHG_CTRL_LIM` au niveau 15 (le courant d'entrée
était déjà limité à 1 A, essai à refaire avec une charge plus forte) et `XM_PROP_NIGHT_CHARGING` (à 58 %).

Laissés de côté volontairement : les propriétés qui déclarent la batterie ou le chargeur authentiques
(`AUTHENTIC`, `PD_VERIFIED`). Android ne les écrit qu'après un vrai échange chiffré ; les forcer pourrait lever des
limites de courant sans contrôle. Idem pour les fausses mesures (`FAKE_TEMP`…) et le mode transport.

`charge_counter` est en mAh dans ce firmware, pas en µAh.

## Power Delivery

Négocié par l'ADSP, sans intervention de Linux. Mesuré le 1er janv. 2027, batterie à 64 % :

| Chargeur | Contrat | Entrée | Batterie |
|---|---|---|---|
| mural simple (DCP) | 5 V, 1 A | 5 W | 0,45 A |
| Power Delivery | 9 V, 2 A | environ 13 W | **1,98 A**, 38 °C |

Le plafond est alors le courant de la batterie, fixé à 2 A par le firmware (`xiaomi/charge_current`).

`xiaomi/apdo_max` vaut 33 avec les deux chargeurs, même sans PD : ce n'est pas la puissance du chargeur branché.

### Plafond de 2 A : levé par l'authentification de la batterie (essai du 1er janv. 2027)

Sans batterie authentifiée, le firmware plafonne le courant à 2 A. Sous HyperOS, `/vendor/bin/batterysecret` envoie
un nombre aléatoire à la jauge (`VERIFY_DIGEST`, n° 1), compare sa réponse à son calcul, puis écrit `authentic`.

Le même programme, non modifié, pris dans la sauvegarde de l'utilisateur, **valide la batterie sous Linux** :

| | `authentic` | Plafond (`xiaomi/charge_current`) |
|---|---|---|
| avant | 0 | 2 A |
| après vérification réussie | 1 | **6 A** |

Le plafond a été lu avec l'entrée du chargeur coupée (`force-discharge`), donc sans charger plus fort.

- Exécution isolée par `bwrap` (ni réseau, ni capacités, `/sys` réduit à la batterie) avec les bibliothèques de
  `system.img` de Waydroid. `property_get` (`ro.product.device` = `diting`) et `klog_write` passent par une petite cale.
- Le patch `0963` fournit `xiaomi/verify_digest` et `xiaomi/authentic` ; le pilote n'accepte `1` qu'après un défi
  auquel la jauge a répondu.
- Le message `VERIFY_DIGEST` fait 52 octets ; la réponse à l'écriture aussi.
- **Ne jamais écrire 0 dans `authentic`.** Le plafond reste à 6 A, et après cette écriture la jauge ne répondait plus :
  le firmware renvoyait le défi tel quel, avec l'ancien comme le nouveau pilote. Le pilote ignore donc le 0. Un
  redémarrage a rétabli la réponse.
- La vérification du chargeur (`pd_verifed`) n'est pas faite : pas de charge 120 W.

Ni le programme ni sa clé n'entrent dans le dépôt.

Installation, avec `bubblewrap` et Waydroid présents (`DOSSIER` : le `vendor` de votre sauvegarde) :

```sh
sudo /usr/lib/charge-diting/importer DOSSIER
```

Le service fait ensuite vérifier la batterie à chaque démarrage (trois essais au plus). Validé au
démarrage du 1er janv. 2027 : batterie authentifiée 40 s après le lancement du noyau, du premier coup.

## Protection thermique

`charge-diting.service` est toujours actif et réduit le courant selon la température de la batterie :

| Température | Courant maximal |
|---|---|
| moins de 40 °C | réglage de l'appli, **3 A** par défaut |
| 40 °C | 2 A |
| 41 °C | 1,5 A |
| 42 °C | 1 A |
| 43,5 °C | 0,5 A |
| 45 °C | charge arrêtée, le chargeur alimente le téléphone |

Il remonte d'un palier une fois 2 °C sous le seuil. Température illisible trois fois de suite : 0,5 A. Ces seuils sont
un choix prudent, pas ceux d'HyperOS. Le palier en cours est dans `/run/charge-diting/palier`.

Essayé sur le téléphone le 1er janv. 2027 avec des seuils abaissés (`CHARGE_DITING_SEUILS`) : 1,48 A, 0,99 A,
0,48 A puis 0 mA mesurés. Vrai échauffement le même jour : la batterie
a atteint 40 °C en charge à 2 A, et le courant est descendu tout seul au palier suivant.

En veille, le service ne surveille plus rien : le courant est limité à 1 A (`system-sleep/charge-diting`). Service
arrêté : 2 A.

## Appli `charge-diting`

Adaptée de [charge-oneplus](https://github.com/rakmahefa/charge-oneplus) :

```sh
cd pkgbuilds/charge-diting && makepkg -si
```

- **Charge** : puissance, température, type de chargeur, limite de charge, essai de coupure, courant maximal.
- **Consommation** : courbe, processus les plus actifs, perte écran éteint.

Différences avec la version OnePlus : sur le diting le courant d'entrée est négocié par l'ADSP, donc l'appli règle
le courant **de la batterie**, et seulement à la baisse. Les options « chargeur non reconnu » et 2,5 / 3 A en
entrée n'ont pas d'équivalent.

Les réglages sont dans `/etc/charge-diting.conf`, appliqués par `charge-diting.service`. Au seuil, la charge s'arrête et le chargeur alimente le téléphone, sans cycler la batterie ; elle
reprend 5 points plus bas. Elle reprend aussi si le câble est retiré, si le niveau est illisible, si le service
s'arrête ou à l'extinction.

**Veille** : tant que la charge n'a pas atteint le seuil, le téléphone ne s'endort pas (l'écran s'éteint
normalement), sinon il dépasserait la limite. Au seuil, il peut s'endormir. Cas restant : débranché puis rebranché
sans jamais se réveiller, il serait alimenté mais ne reprendrait la charge qu'au réveil.
