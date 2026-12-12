// SPDX-License-Identifier: GPL-3.0-or-later
// Module des réglages « Libérer la RAM de Waydroid » : toute la logique est
// dans ui/main.qml (appels à diting-waydroid-ram).

#include <KPluginFactory>
#include <KQuickConfigModule>

class KCMDitingWaydroidRam : public KQuickConfigModule
{
    Q_OBJECT

public:
    KCMDitingWaydroidRam(QObject *parent, const KPluginMetaData &data)
        : KQuickConfigModule(parent, data)
    {
        // chaque interrupteur s'applique tout de suite : pas de bouton Appliquer
        setButtons({});
    }
};

K_PLUGIN_CLASS_WITH_JSON(KCMDitingWaydroidRam, "kcm_diting_waydroid_ram.json")

#include "ditingwaydroidram.moc"
