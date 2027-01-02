import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: win
    visible: true; width: 390; height: 760; title: "Charge"
    property var s: ({})
    property string message: ""
    property bool occupe: false
    property bool allume: true
    function f(v, n, u) { return typeof v !== "number" ? "indisponible" : v.toFixed(n) + " " + u }
    function vaw(u, i, n) {
        if (typeof u !== "number" || typeof i !== "number") return "indisponible"
        return u.toFixed(n) + " V / " + i.toFixed(2) + " A ≈ " + (u * i).toFixed(1) + " W"
    }
    function contrat(u, i) {
        if (typeof u !== "number" || typeof i !== "number") return "indisponible"
        return Number(u.toFixed(1)) + " V, " + Number(i.toFixed(1)) + " A, " + (u * i).toFixed(0) + " W"
    }
    function ouiNon(v) { return typeof v !== "number" ? "indisponible" : v ? "oui" : "non" }
    function maj() { s = pont.etat() }
    function regler(quoi, valeur, attente) { message = attente || ""; occupe = true; pont.regler(quoi, valeur) }
    Component.onCompleted: maj()
    // Écran éteint : ne rien mesurer, seulement guetter son retour
    Timer { interval: win.allume ? 2000 : 15000; running: win.active; repeat: true; triggeredOnStart: true
            onTriggered: { win.allume = pont.ecranAllume(); if (win.allume) win.maj() } }
    Connections { target: pont; function onFini(m) { win.message = m; win.occupe = false; win.maj() } }

    component Ligne: RowLayout {
        property string nom; property string valeur
        Label { text: nom; Layout.fillWidth: true; opacity: 0.7 }
        Label { text: valeur }
    }
    component Titre: Label { Layout.topMargin: 16; font.pixelSize: 18 }
    component Texte: Label { Layout.fillWidth: true; wrapMode: Text.Wrap }

    header: TabBar {
        id: onglets
        TabButton { text: "Charge" }
        TabButton { text: "Consommation" }
    }
    footer: Pane {
        visible: win.message !== ""
        Label { width: parent.width; wrapMode: Text.Wrap; text: win.message }
    }

    StackLayout {
        anchors.fill: parent; currentIndex: onglets.currentIndex
        ScrollView {
            contentWidth: availableWidth
            ColumnLayout {
                x: 20; width: parent.width - 40; spacing: 12
                Label { Layout.topMargin: 20; font.pixelSize: 56; font.weight: Font.Light
                        text: win.f(win.s.puissance, 1, "W") }
                Texte { text: (win.s.niveau ?? "?") + " %, " + (win.s.arretee ? (win.s.palier >= 5 ? "charge arrêtée" : "limite atteinte, charge arrêtée") : (win.s.statut || "état inconnu")) }
                ProgressBar { Layout.fillWidth: true; from: 0; to: 100; value: win.s.niveau ?? 0 }
                Texte { color: "#e5484d"; visible: win.s.temp >= 45
                        text: "Batterie chaude : débranche le chargeur." }
                Texte { color: "#d97706"; visible: win.s.branche === true && win.s.palier > 0
                        text: win.s.palier >= 5 ? "Batterie chaude : charge arrêtée, elle reprendra une fois refroidie."
                            : "Batterie tiède : courant réduit à " + [0, 2, 1.5, 1, 0.5][win.s.palier] + " A au plus." }
                Texte { visible: win.s.pilote === true && win.s.palier === null
                        color: "#e5484d"; text: "Protection thermique arrêtée." }
                Ligne { nom: "Température"; valeur: win.f(win.s.temp, 1, "°C") }
                Ligne { nom: "Batterie"; valeur: win.vaw(win.s.ubat, win.s.ibat, 2) }
                Ligne { nom: "Cycles"; valeur: win.s.cycles ?? "indisponible" }

                Titre { text: "Chargeur" }
                Ligne { nom: "Branché"; valeur: win.s.branche ? "oui" : "non" }
                Ligne { nom: "Entrée"; valeur: win.vaw(win.s.uin, win.s.iin, 2) }
                Ligne { visible: win.s.pilote === true; nom: "Type"; valeur: win.s.type ?? "indisponible" }
                Ligne { nom: "Maximum négocié"; valeur: win.s.branche ? win.contrat(win.s.umax, win.s.imax) : "aucun" }
                Ligne { visible: win.s.pilote === true; nom: "Charge rapide"; valeur: win.ouiNon(win.s.rapide) }
                Ligne { visible: win.s.pilote === true; nom: "Batterie authentifiée"; valeur: win.ouiNon(win.s.authentique) }
                Ligne { visible: win.s.pilote === true; nom: "Chargeur Xiaomi vérifié"; valeur: win.ouiNon(win.s.verifie) }

                Texte { visible: win.s.authentique === 0 && win.s.courant > 2000000; opacity: 0.7
                        text: "Batterie non authentifiée : le firmware s'arrête à 2 A." }

                Texte { Layout.topMargin: 16; visible: win.s.pilote === false
                        text: "Les réglages demandent un noyau linux-diting avec le patch 0963." }

                Titre { visible: win.s.pilote === true; text: "Limite de charge" }
                Texte { visible: win.s.pilote === true; opacity: 0.7
                        text: "Arrête la charge au seuil et la reprend 5 points plus bas ; le chargeur alimente toujours le téléphone. Pas de mise en veille pendant la charge." }
                GridLayout {
                    visible: win.s.pilote === true
                    Layout.fillWidth: true; columns: 3
                    Repeater {
                        model: [0, 70, 75, 80, 85, 90]
                        Button {
                            required property int modelData
                            Layout.fillWidth: true; enabled: !win.occupe
                            text: modelData ? modelData + " %" : "Aucune"
                            highlighted: win.s.limite === modelData
                            onClicked: win.regler("limite", String(modelData))
                        }
                    }
                }
                Button {
                    visible: win.s.pilote === true
                    Layout.fillWidth: true; enabled: !win.occupe && win.s.branche === true
                    text: "Essayer l'arrêt de la charge (10 s)"
                    onClicked: win.regler("essai", "arret", "Essai en cours…")
                }

                Titre { visible: win.s.pilote === true; text: "Courant de charge maximal" }
                Texte { visible: win.s.pilote === true; opacity: 0.7
                        text: "Le chargeur et la chaleur peuvent le réduire. Moins de courant chauffe et use moins la batterie." }
                GridLayout {
                    visible: win.s.pilote === true
                    Layout.fillWidth: true; Layout.bottomMargin: 20; columns: 3
                    Repeater {
                        model: [500000, 1000000, 2000000, 3000000, 4000000]
                        Button {
                            required property int modelData
                            Layout.fillWidth: true; enabled: !win.occupe
                            text: modelData / 1000000 + " A"
                            highlighted: win.s.courant === modelData
                            onClicked: win.regler("courant", String(modelData))
                        }
                    }
                }
            }
        }
        Conso {}
    }
}
