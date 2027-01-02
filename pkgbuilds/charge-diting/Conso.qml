import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ScrollView {
    id: page
    contentWidth: availableWidth
    property var c: ({})
    property var points: []
    property var repere: null
    property string resultat: ""
    function moy() { return points.length ? points.reduce((a, b) => a + b, 0) / points.length : 0 }
    function maj() {
        c = pont.conso()
        if (typeof c.w === "number") { points = points.concat([c.w]).slice(-120); courbe.requestPaint() }
    }
    Timer { interval: 3000; running: win.allume && Qt.application.active; repeat: true; triggeredOnStart: true; onTriggered: page.maj() }

    ColumnLayout {
        x: 20; width: page.width - 40; spacing: 12
        Label { Layout.topMargin: 16; font.pixelSize: 48; font.weight: Font.Light
                text: typeof page.c.w === "number" ? page.c.w.toFixed(2) + " W" : "indisponible" }
        Label { Layout.fillWidth: true; wrapMode: Text.Wrap
                text: "Flux batterie : négatif = décharge. Moyenne " + page.moy().toFixed(2) + " W sur " + page.points.length + " mesures." }
        Canvas {
            id: courbe
            Layout.fillWidth: true; Layout.preferredHeight: 140
            onPaint: {
                const g = getContext("2d"); g.reset()
                const m = Math.max(1, ...page.points.map(Math.abs))
                g.strokeStyle = "#808080"; g.beginPath(); g.moveTo(0, height / 2); g.lineTo(width, height / 2); g.stroke()
                g.strokeStyle = "#3daee9"; g.lineWidth = 2; g.beginPath()
                page.points.forEach((v, i) => {
                    const x = i * width / 119, y = height / 2 - v / m * (height / 2 - 4)
                    i ? g.lineTo(x, y) : g.moveTo(x, y)
                })
                g.stroke()
            }
        }
        Label { text: "Luminosité : " + (page.c.lum ?? "?") + " %" }
        Label { text: "CPU (MHz par groupe) : " + (page.c.freqs || "?") }
        Label { font.pixelSize: 18; text: "Processus les plus actifs" }
        Label { Layout.fillWidth: true; wrapMode: Text.Wrap; text: (page.c.top || []).join("\n") || "mesure en cours" }

        Label { Layout.topMargin: 12; font.pixelSize: 18; text: "Test écran éteint" }
        Label { Layout.fillWidth: true; wrapMode: Text.Wrap
                text: "Débranche, touche Démarrer, éteins l'écran 30 min ou plus, puis touche Terminer." }
        RowLayout {
            Button { text: "Démarrer"; onClicked: { page.repere = page.c; page.resultat = "Test en cours." } }
            Button {
                text: "Terminer"; enabled: page.repere !== null
                onClicked: {
                    page.maj()
                    const h = (page.c.t - page.repere.t) / 3600
                    const d = page.repere.mah - page.c.mah
                    page.resultat = (typeof d !== "number" || isNaN(d)) ? "La jauge ne donne pas la charge restante."
                        : h < 0.25 ? "Trop court : attends au moins 15 minutes."
                        : "Perte : " + d.toFixed(0) + " mAh en " + (h * 60).toFixed(0) + " min, soit " + (d / h).toFixed(0) + " mA en moyenne."
                    page.repere = null
                }
            }
        }
        Label { Layout.fillWidth: true; Layout.bottomMargin: 20; wrapMode: Text.Wrap; text: page.resultat }
    }
}
