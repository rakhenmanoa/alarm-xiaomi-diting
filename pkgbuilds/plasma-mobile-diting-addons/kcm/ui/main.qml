// SPDX-License-Identifier: GPL-3.0-or-later
//
// Module des réglages (plasma-settings) : un interrupteur par app Waydroid,
// « Libérer la RAM à la fermeture ». Passe par diting-waydroid-ram
// (list / on / off). Remplace le patch 0002 de plasma-mobile-diting, qui
// modifiait la page Waydroid de Plasma Mobile (compilée, donc perdue à
// chaque mise à jour de plasma-mobile).

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2

import org.kde.kirigami as Kirigami
import org.kde.kcmutils as KCM
import org.kde.kirigamiaddons.formcard as FormCard
import org.kde.plasma.plasma5support as P5Support

KCM.SimpleKCM {
    id: root

    title: i18nc("@title", "Libérer la RAM de Waydroid")

    // false tant que diting-waydroid-ram n'a pas répondu, ou s'il est absent
    property bool ready: false
    property bool missing: false
    // [{ id: "com.exemple", name: "Exemple", on: true }, …]
    property var apps: []

    function refresh(): void {
        shell.connectSource("diting-waydroid-ram list")
    }

    function set(packageName: string, on: bool): void {
        if (!/^[A-Za-z0-9_.]+$/.test(packageName)) {
            return
        }
        shell.connectSource("diting-waydroid-ram " + (on ? "on " : "off ") + packageName)
    }

    P5Support.DataSource {
        id: shell
        engine: "executable"
        connectedSources: []

        onNewData: (source, data) => {
            disconnectSource(source)
            if (source !== "diting-waydroid-ram list") {
                // relit l'état réel après on/off
                root.refresh()
                return
            }
            const ok = data["exit code"] === 0
            root.missing = !ok
            root.ready = true
            const found = []
            // lignes « [x] com.exemple   Nom de l'app » ou « [ ] … »
            for (const line of (data["stdout"] ?? "").split("\n")) {
                const m = line.match(/^\[([x ])\]\s+(\S+)\s*(.*)$/)
                if (m) {
                    found.push({ id: m[2], name: m[3].trim() || m[2], on: m[1] === "x" })
                }
            }
            found.sort((a, b) => a.name.localeCompare(b.name))
            root.apps = found
        }
    }

    // les raccourcis Waydroid apparaissent et disparaissent avec les installations
    Timer {
        interval: 5000
        repeat: true
        running: root.visible
        triggeredOnStart: true
        onTriggered: root.refresh()
    }

    ColumnLayout {
        spacing: 0

        FormCard.FormHeader {
            title: i18nc("@title:group", "Applications Waydroid")
        }

        FormCard.FormCard {
            FormCard.FormTextDelegate {
                visible: root.ready && root.missing
                text: i18n("diting-waydroid-ram n'est pas installé.")
                description: i18n("Installez le paquet diting-waydroid-ram pour utiliser cette option.")
            }

            FormCard.FormTextDelegate {
                visible: root.ready && !root.missing && root.apps.length === 0
                text: i18n("Aucune application Waydroid trouvée.")
            }

            Repeater {
                model: root.apps

                delegate: FormCard.FormSwitchDelegate {
                    required property var modelData

                    text: modelData.name
                    description: modelData.id
                    checked: modelData.on

                    onToggled: {
                        root.set(modelData.id, checked)
                        // revient à l'état relu, au cas où la commande échoue
                        checked = Qt.binding(() => modelData.on)
                    }
                }
            }
        }

        FormCard.FormSectionText {
            text: i18n("Quand l'option est activée, la mémoire de Waydroid est récupérée à la fermeture de l'application.")
        }
    }
}
