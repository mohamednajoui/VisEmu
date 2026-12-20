pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

ColumnLayout {
    id: board
    required property var host
    required property RuleDraft draft
    readonly property bool mapView: !host.narrow && !draft.listMode
    readonly property bool editing: !draft.wiring && !draft.testing
    readonly property var first: sources.count ? sources.itemAt(0)?.control : start
    readonly property var preview: draft.testing && !draft.problem ?
        host.bridge.previewRule(draft.targets, draft.simulated) : ({})
    readonly property var results: preview.results || []
    readonly property string summary: {
        if (preview.error) return preview.error
        const active = draft.targets.filter((_, i) => results[i])
        if (!active.length) return "Ninguna acción activa"
        if (active.length === 1) return draft.describe(active[0])
        return active.length + " acciones activas"
    }
    readonly property color sky: host.mint
    spacing: 14

    component Button: WorkshopButton { theme: board.host }
    component Caption: Text {
        Layout.fillWidth: true
        font.family: board.host.font.family
        font.pixelSize: 20
        color: board.host.muted
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        Accessible.role: Accessible.StaticText
        Accessible.name: text
    }
    component Heading: Caption {
        font.pixelSize: 25
        font.weight: Font.DemiBold
        Accessible.role: Accessible.Heading
    }

    function focusBoard() {
        Qt.callLater(host.focusFirst)
    }

    function wire(index) {
        draft.connectAction(index)
        focusBoard()
    }

    Heading {
        visible: !sources.count
        text: "Condición inicial"
        color: host.paper
    }
    Caption {
        visible: !sources.count
        text: "Elige una condición para empezar."
    }
    Button {
        id: start
        visible: !sources.count
        Layout.fillWidth: true
        primary: true
        text: "Elegir cuándo se activa"
        glyph: "\uf04b"
        onClicked: host.pickBlock(0)
    }
    Heading {
        visible: !board.editing
        text: draft.testing ? "Prueba de conexiones" : "¿Qué activa esta acción?"
        color: host.paper
    }
    Caption {
        visible: sources.count > 0 && text !== ""
        text: preview.error ? preview.error :
              draft.testing ? "Simula condiciones sin afectar a la partida." :
              draft.wiring ? "Marca las condiciones para «" + draft.describe(draft.targets[draft.linking]) + "»." :
              draft.targets.length ? draft.problem : ""
        color: board.editing ? host.focusRing : host.muted
    }
    GridLayout {
        visible: sources.count > 0
        Layout.fillWidth: true
        columns: board.mapView ? 3 : 1
        columnSpacing: 0
        rowSpacing: 18
        ColumnLayout {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.alignment: Qt.AlignTop
            spacing: 12
            Heading { text: "Cuando"; color: board.sky }
            Repeater {
                id: sources
                model: draft.sources.length
                delegate: Rectangle {
                    id: source
                    required property int index
                    readonly property var control: trigger
                    readonly property var block: draft.sources[index]
                    readonly property bool chosen: draft.testing ? draft.simulated[index] === true : draft.selected.includes(index)
                    Layout.fillWidth: true
                    implicitHeight: trigger.implicitHeight + 10 + (filterButton.visible ? filterButton.implicitHeight + 4 : 0)
                    radius: 8
                    color: board.editing ? host.panel : "transparent"
                    border.width: board.editing ? 1 : 0
                    border.color: "#394342"
                    onYChanged: wires.requestPaint()
                    onHeightChanged: wires.requestPaint()
                    Button {
                        id: trigger
                        x: 5
                        y: 5
                        width: source.width - 10 - (removeSource.visible ? removeSource.width : 0)
                        flatStyle: board.editing
                        primary: !board.editing && source.chosen
                        glyph: board.editing ? "\uf304" : primary ? "\uf058" : "\uf111"
                        text: source.block ? (board.editing ? draft.phrase(source.block) : draft.describe(source.block)) : ""
                        hint: board.editing ? "Editar condición" : draft.wiring ? "Conectar o desconectar" : "Simular condición"
                        Accessible.role: board.editing ? Accessible.Button : Accessible.CheckBox
                        Accessible.checkable: !board.editing
                        Accessible.checked: primary
                        onClicked: {
                            if (board.editing) host.editBlock(source.index)
                            else draft.toggleSource(source.index)
                        }
                    }
                    Button {
                        id: filterButton
                        visible: board.editing && !!source.block?.processor
                        x: trigger.x
                        width: trigger.width
                        y: trigger.y + trigger.height + 4
                        glyph: "\uf0b0"
                        text: source.block?.processor ? draft.phrase(source.block.processor) : ""
                        Accessible.name: "Editar filtro de " + trigger.text + ". " + text
                        onClicked: host.editFilter(source.index)
                    }
                    Button {
                        id: removeSource
                        visible: board.editing && sources.count > 1
                        anchors.right: parent.right
                        anchors.rightMargin: 5
                        anchors.verticalCenter: parent.verticalCenter
                        width: 52
                        glyph: "\uf00d"
                        flatStyle: true
                        Accessible.name: "Quitar condición " + trigger.text
                        onClicked: {
                            draft.remove(source.index)
                            board.focusBoard()
                        }
                    }
                }
            }
            Button {
                visible: board.editing && sources.count < 16 && targets.count > 0
                Layout.fillWidth: true
                glyph: "\u002b"
                text: "Añadir condición"
                onClicked: host.pickBlock(-1)
            }
        }
        Canvas {
            id: wires
            visible: board.mapView
            Layout.preferredWidth: 126
            Layout.fillHeight: true
            Accessible.ignored: true
            readonly property var edges: draft.wiring ? [draft.selected] : draft.targets.map(t => t.inputs)
            readonly property var sample: draft.simulated
            readonly property bool testing: draft.testing
            readonly property int highlight: {
                if (!board.editing) return -1
                for (let j = 0; j < targets.count; ++j) {
                    if (targets.itemAt(j)?.highlight) return j
                }
                return -1
            }
            onHighlightChanged: requestPaint()
            onEdgesChanged: requestPaint()
            onSampleChanged: requestPaint()
            onTestingChanged: requestPaint()
            onVisibleChanged: requestPaint()
            onPaint: {
                const ctx = getContext("2d")
                ctx.clearRect(0, 0, width, height)
                for (let j = 0; j < edges.length; ++j) {
                    const target = targets.itemAt(j)
                    if (!target) continue
                    const inputs = edges[j]
                    for (let k = 0; k < inputs.length; ++k) {
                        const i = inputs[k]
                        const source = sources.itemAt(i)
                        if (!source) continue
                        const start = source.y + source.height / 2
                        const offset = (k - (inputs.length - 1) / 2) * Math.min(20, target.height / inputs.length)
                        const end = target.y + target.height / 2 + offset
                        const color = testing ? (sample[i] ? host.mint : "#60707a") :
                                      highlight === j ? host.focusRing : highlight < 0 ? board.sky : "#60707a"
                        ctx.strokeStyle = color
                        ctx.fillStyle = color
                        ctx.lineWidth = 3
                        ctx.beginPath()
                        ctx.moveTo(6, start)
                        ctx.bezierCurveTo(width * 0.55, start, width * 0.45, end, width - 12, end)
                        ctx.stroke()
                        ctx.beginPath()
                        ctx.arc(6, start, 5, 0, 2 * Math.PI)
                        ctx.fill()
                        ctx.beginPath()
                        ctx.moveTo(width - 14, end - 7)
                        ctx.lineTo(width, end)
                        ctx.lineTo(width - 14, end + 7)
                        ctx.closePath()
                        ctx.fill()
                    }
                }
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.alignment: Qt.AlignTop
            spacing: 12
            Heading { text: "Entonces"; color: host.mint }
            Repeater {
                id: targets
                model: draft.wiring ? 1 : draft.targets.length
                delegate: Rectangle {
                    id: target
                    required property int index
                    readonly property var block: draft.targets[draft.wiring ? draft.linking : index]
                    readonly property int position: draft.sources.length + index
                    readonly property bool lit: board.results[index] === true
                    readonly property bool highlight: editAction.hovered || editAction.activeFocus ||
                                                     links.hovered || links.activeFocus
                    readonly property string title: block ? draft.describe(block) : ""
                    readonly property string inputs: block ? draft.inputsText(block) : ""
                    Layout.fillWidth: true
                    implicitHeight: contents.implicitHeight + 12
                    radius: 8
                    color: host.panel
                    border.color: lit ? host.mint : "#394342"
                    border.width: lit ? 3 : 1
                    onYChanged: wires.requestPaint()
                    onHeightChanged: wires.requestPaint()
                    ColumnLayout {
                        id: contents
                        anchors.centerIn: parent
                        width: parent.width - 12
                        spacing: 2
                        Caption {
                            visible: !board.editing
                            Layout.margins: 10
                            text: target.title
                            color: host.paper
                            font.pixelSize: 20
                            font.weight: Font.DemiBold
                        }
                        RowLayout {
                            visible: board.editing
                            Layout.fillWidth: true
                            spacing: 2
                            Button {
                                id: editAction
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1
                                flatStyle: true
                                text: target.title
                                glyph: "\uf304"
                                hint: "Editar acción. " + target.inputs
                                onClicked: host.editBlock(target.position)
                            }
                            Button {
                                visible: target.index > 0
                                Layout.preferredWidth: 50
                                flatStyle: true
                                glyph: "\uf062"
                                Accessible.name: "Subir " + target.title
                                onClicked: {
                                    draft.moveUp(target.position)
                                    board.focusBoard()
                                }
                            }
                            Button {
                                Layout.preferredWidth: 50
                                flatStyle: true
                                glyph: "\uf00d"
                                Accessible.name: "Quitar acción " + target.title
                                onClicked: {
                                    draft.remove(target.position)
                                    board.focusBoard()
                                }
                            }
                        }
                        RowLayout {
                            visible: board.editing && (sources.count > 1 || !target.inputs || !board.mapView)
                            Layout.fillWidth: true
                            Button {
                                id: links
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1
                                visible: sources.count > 1 || !target.inputs
                                glyph: "\uf0c1"
                                text: target.inputs ? target.inputs : "Conectar"
                                primary: !target.inputs
                                Accessible.name: "Cambiar conexiones de " + target.title + ". " + text
                                hint: "Elegir qué condiciones activan esta acción"
                                onClicked: board.wire(target.index)
                            }
                            Caption {
                                visible: sources.count === 1 && target.inputs !== "" && !board.mapView
                                text: "Cuando " + target.inputs
                            }
                        }
                        Caption {
                            visible: !draft.wiring
                            Layout.leftMargin: 12
                            Layout.bottomMargin: 6
                            font.pixelSize: 20
                            color: target.lit ? host.mint : host.muted
                            text: draft.testing ? (target.lit ? "Se activa" : "En espera") + " · " + target.inputs :
                                  target.block && draft.find(target.block)?.kind === "action" ?
                                  "Una vez por activación" : "Mientras se cumpla"
                        }
                    }
                }
            }
            Button {
                visible: board.editing && draft.canAdd
                Layout.fillWidth: true
                glyph: "\u002b"
                text: targets.count ? "Añadir acción" : "Elegir qué pasa"
                primary: !targets.count
                onClicked: host.pickBlock(draft.blocks.length)
            }
            Caption {
                visible: draft.wiring && draft.selected.length > 1
                text: "¿Cuántas deben cumplirse?"
            }
            RowLayout {
                visible: draft.wiring && draft.selected.length > 1
                Layout.fillWidth: true
                Repeater {
                    model: ["Cualquiera", "Todas a la vez"]
                    delegate: Button {
                        required property int index
                        required property string modelData
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        text: modelData
                        primary: draft.together === (index === 1)
                        Accessible.role: Accessible.RadioButton
                        Accessible.checked: primary
                        Accessible.checkable: true
                        onClicked: draft.together = index === 1
                    }
                }
            }
        }
    }
}
