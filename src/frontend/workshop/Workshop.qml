pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Dialogs

ApplicationWindow {
    id: win
    required property QtObject bridge
    required property var rows
    required property bool manage
    required property bool playing
    required property bool pad
    required property int edit

    visible: true
    width: Math.min(1080, Screen.desktopAvailableWidth)
    height: Math.min(780, Screen.desktopAvailableHeight - 48)
    minimumWidth: 480
    minimumHeight: 420
    title: "VisEmu · Taller de ayudas"
    color: "#15191b"
    font.family: "Ubuntu"
    font.pixelSize: 21

    readonly property color ink: "#15191b"
    readonly property color paper: "#f0f3ef"
    readonly property color mint: "#abe9bf"
    readonly property color muted: "#a6b2ae"
    readonly property color panel: "#202527"
    readonly property color focusRing: "#e8c877"
    property var catalog: bridge.catalog()
    RuleDraft {
        id: recipe
        modules: win.catalog.mods
        onBlocksChanged: if (win.page === "rule") { win.confirm = ""; win.feedback = "" }
        onTestingChanged: win.confirm = ""
        onLinkingChanged: win.confirm = ""
    }
    readonly property var goals: page === "pick" ? recipe.choices :
                                 catalog.goals.concat(catalog.mods.filter(item => item.kind === "module"))
    readonly property bool inRecipe: page === "rule" || page === "pick" || (page === "module" && modOrigin === "rule")
    readonly property var savedMods: catalog.mods.filter(mod => mod.saved)
    property var selectedMod: null
    property var settings: ({})
    property string modOrigin: "goals"
    property string modNotice: ""
    property var removing: null
    property string page: manage ? "list" : "goals"
    property var goal: null
    property var draft: null
    property bool editing: false
    property bool fromList: manage
    property bool choosingExtra: false
    property string feedback: ""
    property string confirm: ""
    property var previous: null
    readonly property var saved: rows.filter(row => row.saved)
    readonly property bool narrow: width < 870

    FolderDialog {
        id: source
        title: "Elige la carpeta con manifest.json y main.py"
        onAccepted: output.open()
    }
    FileDialog {
        id: output
        title: "Guardar módulo compilado"
        fileMode: FileDialog.SaveFile
        defaultSuffix: "vismod"
        nameFilters: ["Módulos de VisEmu (*.vismod)"]
        onAccepted: {
            let error = bridge.compileMod(source.selectedFolder, selectedFile)
            modNotice = error ? "No se pudo compilar. " + error :
                       "Módulo compilado. Usa «Instalar módulo» para añadirlo al taller."
            view.contentY = 0
        }
    }
    FileDialog {
        id: picker
        title: "Instalar módulos de VisEmu"
        fileMode: FileDialog.OpenFiles
        nameFilters: ["Módulos de VisEmu (*.vismod)"]
        onAccepted: installPackages(selectedFiles)
    }
    function installPackages(files) {
        const errors = []
        for (const file of files) {
            const error = bridge.install(file)
            if (error) errors.push(error)
        }
        catalog = bridge.catalog()
        const count = files.length - errors.length
        modNotice = [count === 1 ? "Módulo instalado." : count + " módulos instalados.", ...errors].join("\n")
        view.contentY = 0
        Qt.callLater(focusFirst)
    }
    function uninstallPackage() {
        const error = bridge.uninstall(removing.id, removing.digest)
        catalog = bridge.catalog()
        go(catalog.installed.length ? "packages" : "goals")
        modNotice = error || "Se ha desinstalado «" + removing.name + "»."
        removing = null
    }
    function beginRule(rule) {
        recipe.begin(rule)
        go("rule")
    }
    function pickBlock(index) {
        if (page !== "module" || selectedMod.kind !== "processor") recipe.pendingSignal = null
        recipe.position = index
        go("pick")
    }
    function editBlock(index) {
        recipe.position = index
        const block = recipe.blocks[index]
        const item = recipe.find(block)
        if (!item || item.digest !== block.digest) {
            pickBlock(index)
            return
        }
        modOrigin = "rule"
        selectedMod = item
        settings = Object.assign({}, block.values)
        go("module")
    }
    function editFilter(index) {
        recipe.position = index
        const block = recipe.blocks[index]
        const item = recipe.find(block)
        if (!item || item.digest !== block.digest) {
            pickBlock(index)
            return
        }
        recipe.pendingSignal = {id: block.id, digest: block.digest, values: block.values}
        openFilter()
    }
    function openFilter() {
        modOrigin = "rule"
        const old = recipe.blocks[recipe.position]?.processor
        const filter = old && recipe.choices.find(m => m.id === old.id && m.digest === old.digest)
        if (filter) {
            selectedMod = filter
            settings = Object.assign({}, old.values)
            go("module")
        } else go("pick")
    }
    function acceptBlock() {
        for (const field of selectedMod.fields) {
            if (field.type === "text" && !settings[field.key].trim()) {
                feedback = "Escribe un texto en «" + field.label + "»."
                return
            }
        }
        recipe.put(selectedMod, settings)
        if (recipe.pendingSignal) openFilter()
        else if (recipe.blocks.length === 1) pickBlock(1)
        else go("rule")
    }
    function finishRule(error, message) {
        if (error) {
            feedback = error
            return
        }
        catalog = bridge.catalog()
        previous = null
        fromList = true
        go("list")
        feedback = message
    }
    function saveRule() {
        if (recipe.problem || recipe.wiring || recipe.testing) return
        const name = recipe.name.trim() || recipe.autoName.slice(0, 80)
        finishRule(bridge.saveRule(recipe.key, name, recipe.blocks),
                   playing ? "Combinación activada." : "La combinación se iniciará al abrir un juego.")
    }
    function choose(item) {
        if (item.defaults) {
            goal = item
            go("keys")
        } else {
            modOrigin = page === "pick" ? "rule" : page
            selectedMod = item
            settings = Object.assign({}, item.values)
            go("module")
        }
    }
    function setValue(key, value) {
        let copy = Object.assign({}, settings)
        copy[key] = value
        settings = copy
    }
    function applyModule(mod, values, enabled) {
        let error = bridge.applyMod(mod.id, mod.digest, values, enabled)
        if (error) {
            feedback = "No se pudo aplicar el cambio. " + error
            return
        }
        catalog = bridge.catalog()
        previous = null
        fromList = true
        go("list")
        feedback = !enabled ? "Módulo desactivado." :
                   playing ? "Módulo activado." : "El módulo se iniciará al abrir un juego."
    }
    function lookup(index) { return rows.find(row => row.id === index) }
    function nameOf(index) { return lookup(index).name }
    function seconds(time) { return Number(time.toFixed(2)).toLocaleString(Qt.locale("es_ES"), "f", 2) + " s" }
    function summary(row) {
        let parts = []
        if (row.other >= 0) parts.push("También pulsa " + nameOf(row.other))
        if (row.latch) parts.push("Se queda pulsado")
        if (row.repeat) parts.push("Repite " + row.rate + (row.rate === 1 ? " vez/s" : " veces/s"))
        if (row.dwell > 0) parts.push("Sin clic tras " + seconds(row.dwell))
        return parts.join("  ·  ")
    }
    function describe(row) {
        if (!(row.latch || row.repeat || row.dwell || row.other >= 0))
            return "Elige al menos un ajuste para cambiar cómo funciona " + row.name + "."
        let key = row.name
        let target = key + (row.other >= 0 ? " y " + nameOf(row.other) : "")
        if (row.latch && !row.repeat && row.dwell === 0)
            return "Pulsa " + key + " una vez para mantener " + (row.other >= 0 ? "pulsados " + target : "el botón pulsado")
                   + ". Vuelve a pulsar para soltar."
        let start = row.dwell > 0 ? "Deja el puntero sobre " + key + " durante " + seconds(row.dwell)
                                  : (row.latch ? "Pulsa " : "Mantén pulsado ") + key
        let effect = row.repeat ? "Se repetirá la pulsación de " + target + " " + row.rate
                                  + (row.rate === 1 ? " vez por segundo." : " veces por segundo.")
                                : target + (row.other >= 0 ? " se pulsarán a la vez." : " quedará pulsado.")
        let stop = row.latch ? (row.dwell > 0 ? "Retira el puntero y vuelve a colocarlo para soltar."
                                             : "Vuelve a pulsar para soltar.")
                             : (row.dwell > 0 ? "Retira el puntero para soltar." : "Suelta para parar.")
        return start + ". " + effect + " " + stop
    }
    function go(next) {
        if (next === "list" || next === "goals") recipe.pendingSignal = null
        feedback = ""
        modNotice = ""
        confirm = ""
        page = next
        view.contentY = 0
        Qt.callLater(focusFirst)
    }
    function focusFirst() {
        if (body.item && body.item.first) body.item.first.forceActiveFocus(Qt.TabFocusReason)
    }
    function leaveRule(destination) {
        if (inRecipe && recipe.changed) {
            discard.destination = destination
            discard.open()
        } else go(destination)
    }
    function back() {
        if (confirm) { confirm = ""; focusFirst(); return }
        if (page === "rule" && (recipe.wiring || recipe.testing)) {
            recipe.linking = -1
            recipe.testing = false
            Qt.callLater(focusFirst)
            return
        }
        if (page === "removePackage") go("packages")
        else if (page === "packages") go("goals")
        else if (page === "module" && recipe.pendingSignal) go("pick")
        else if (page === "pick" && recipe.pendingSignal) {
            const signal = recipe.pendingSignal
            recipe.pendingSignal = null
            selectedMod = recipe.find(signal)
            settings = Object.assign({}, signal.values)
            go("module")
        }
        else if (page === "module") go(modOrigin)
        else if (page === "pick") go("rule")
        else if (page === "rule") leaveRule(recipe.key ? "list" : "goals")
        else if (page === "pair") go(choosingExtra ? "test" : "keys")
        else if (page === "keys") go("goals")
        else if (page === "test") {
            choosingExtra = false
            go(editing ? "list" : goal.pair ? "pair" : "keys")
        }
        else if (page === "goals" && fromList) go("list")
        else bridge.finish("cancel")
    }
    function start(row) {
        editing = true
        choosingExtra = false
        draft = Object.assign({}, row)
        go("test")
    }
    function selectKey(row) {
        if (page === "pair") {
            draft = Object.assign({}, draft, {other: row.id})
            choosingExtra = false
            go("test")
            return
        }
        editing = false
        choosingExtra = false
        draft = Object.assign({}, row, goal.defaults, {other: -1})
        go(goal.pair ? "pair" : "test")
    }
    function change(values) {
        draft = Object.assign({}, draft, values)
        feedback = ""
        confirm = ""
    }
    function commit(row, message, undo = false) {
        const showPad = undo ? previous.pad : pad || (row.enabled && row.dwell > 0)
        if (!bridge.save(row, showPad)) {
            feedback = "No se pudo guardar. Comprueba los permisos de la carpeta de VisEmu y vuelve a intentarlo."
            return
        }
        previous = undo ? null : {row: lookup(row.id), pad: pad}
        pad = showPad
        rows = rows.map(r => r.id === row.id ? row : r)
        fromList = true
        go("list")
        feedback = message
    }
    function saveDraft() {
        if (draft.saved && !editing && confirm !== "replace") {
            confirm = "replace"
            return
        }
        commit(Object.assign({}, draft, {enabled: true, saved: true}), "Ayuda de " + draft.name + " activada en todos los juegos.")
    }
    function removeDraft() {
        if (confirm !== "remove") { confirm = "remove"; return }
        commit(Object.assign({}, draft, {saved: false, enabled: false, latch: false, repeat: false,
                                          dwell: 0, other: -1}), "Ayuda de " + draft.name + " eliminada.")
    }
    Component.onCompleted: {
        if (edit >= 0) start(lookup(edit))
        else Qt.callLater(focusFirst)
    }
    Shortcut { sequence: "Escape"; enabled: !discard.visible; onActivated: win.back() }
    onClosing: event => {
        if (inRecipe && recipe.changed) {
            event.accepted = false
            leaveRule("close")
        }
    }

    Dialog {
        id: discard
        property string destination
        anchors.centerIn: parent
        width: Math.min(540, win.width - 40)
        modal: true
        focus: true
        padding: 20
        closePolicy: Popup.CloseOnEscape
        background: Rectangle { radius: 12; color: win.ink; border.color: win.muted }
        onOpened: keepEditing.forceActiveFocus(Qt.TabFocusReason)
        onAccepted: {
            if (destination === "close") bridge.finish("cancel")
            else win.go(destination)
        }
        contentItem: ColumnLayout {
            spacing: 16
            Copy {
                Layout.fillWidth: true
                text: "¿Salir sin guardar los cambios de esta ayuda?"
                Accessible.role: Accessible.Heading
                Accessible.name: text
            }
            Action {
                id: keepEditing
                Layout.fillWidth: true
                primary: true
                text: "Seguir editando"
                onClicked: discard.reject()
            }
            Action {
                Layout.fillWidth: true
                text: "Salir sin guardar"
                onClicked: discard.accept()
            }
        }
    }

    component Copy: Text {
        color: win.paper
        font.family: win.font.family
        font.pixelSize: 20
        wrapMode: Text.WordWrap
        textFormat: Text.PlainText
    }
    component LabelTitle: Copy {
        font.pixelSize: win.narrow ? 30 : 37
        font.weight: Font.DemiBold
        Accessible.role: Accessible.Heading
        Accessible.name: text
    }
    component Symbol: Text {
        font.family: "Font Awesome 6 Free"
        font.weight: Font.Black
        font.pixelSize: 22
        Accessible.ignored: true
    }
    component Action: WorkshopButton { theme: win }

    function reveal(control) {
        if (!body.item || discard.visible || control.parent === top || control.parent === bottom) return
        const y = control.mapToItem(view.contentItem, 0, 0).y
        if (y < view.contentY) view.contentY = Math.max(0, y - 10)
        else if (y + control.height > view.contentY + view.height)
            view.contentY = Math.max(0, Math.min(view.contentHeight - view.height, y + control.height - view.height + 10))
    }

    header: Item {
        height: top.implicitHeight + 18
        Rectangle { anchors.fill: parent; color: win.panel; z: -1 }
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: "#394342" }
        RowLayout {
            id: top
            width: Math.min(940, parent.width - 40)
            anchors.centerIn: parent
            spacing: 10
            Action {
                text: page === "list" || (page === "goals" && !fromList) ? "Cerrar" : "Atrás"
                glyph: "\uf060"
                flatStyle: true
                onClicked: win.back()
            }
            Item { Layout.fillWidth: true }
            Image {
                source: win.bridge.logo
                sourceSize: Qt.size(270, 72)
                Layout.preferredWidth: 135
                Layout.preferredHeight: 36
                fillMode: Image.PreserveAspectFit
                visible: !win.narrow
                Accessible.role: Accessible.Graphic
                Accessible.name: "VisEmu"
            }
            Item { Layout.fillWidth: true }
            Action {
                text: page === "list" ? "Mando y barrido" : "Mis ayudas"
                glyph: page === "list" ? "\uf11b" : "\uf29a"
                onClicked: {
                    if (page === "list") bridge.finish("pad")
                    else { fromList = true; leaveRule("list") }
                }
            }
        }
    }

    Flickable {
        id: view
        anchors.fill: parent
        clip: true
        contentWidth: width
        contentHeight: body.height + 40
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        Loader {
            id: body
            y: 12
            width: Math.min(940, view.width - 48)
            anchors.horizontalCenter: parent.horizontalCenter
            sourceComponent: page === "goals" || page === "pick" ? goalsPage : page === "list" ? listPage :
                             page === "packages" ? packagesPage : page === "removePackage" ? removePage :
                             page === "rule" ? rulePage :
                             page === "module" ? modulePage : page === "test" ? testPage : keysPage
        }
    }

    Component {
        id: goalsPage
        ColumnLayout {
            readonly property var first: combine.visible ? combine : choices.itemAt(0) || install
            readonly property bool empty: !catalog.installed.length
            spacing: 8
            GridLayout {
                Layout.fillWidth: true
                columns: win.narrow ? 1 : 2
                LabelTitle {
                    Layout.fillWidth: true
                    text: page !== "pick" ? (empty ? "Instala tu primer módulo" : "Crear una ayuda") :
                          recipe.pendingSignal ? "¿Qué quieres detectar?" : recipe.pickingCondition ?
                          "¿Cuándo se activa?" : "¿Qué quieres que pase?"
                }
                Action {
                    id: install
                    primary: empty || (page === "pick" && !goals.length)
                    text: "Instalar módulo"
                    glyph: "\uf07c"
                    onClicked: picker.open()
                }
            }
            Copy {
                Layout.fillWidth: true
                text: page !== "pick" ? (empty ? "Importa un archivo .vismod para empezar." :
                      !recipe.conditions.length && !goals.length ? "Instala una señal o una condición para indicar cuándo actuar." :
                      !recipe.actions.length && !goals.length ? "Instala una acción para responder a los datos del juego." :
                      "") :
                      recipe.pendingSignal ? (recipe.phrase(recipe.pendingSignal) + " · " +
                          (goals.length ? "Elige cómo interpretar este dato." : "Instala un filtro compatible con este dato.")) :
                      !goals.length ? "No quedan bloques compatibles. Puedes instalar otro módulo." :
                      recipe.pickingCondition ? "" :
                      ""
                visible: text !== ""
                color: win.muted
                Layout.bottomMargin: 8
            }
            Action {
                visible: page === "goals" && !empty
                text: "Módulos instalados (" + catalog.installed.length + ")"
                glyph: "\uf12e"
                onClicked: go("packages")
            }
            Copy {
                Layout.fillWidth: true
                visible: text !== ""
                color: win.focusRing
                text: [modNotice, ...catalog.warnings].filter(Boolean).join("\n")
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }
            Action {
                id: combine
                Layout.fillWidth: true
                Layout.bottomMargin: 8
                primary: true
                visible: page === "goals" && recipe.conditions.length > 0 && recipe.actions.length > 0
                glyph: "\uf126"
                text: "Combinar módulos"
                hint: "Elige cuándo se activa la ayuda y qué acciones realiza."
                onClicked: beginRule(null)
            }
            Repeater {
                id: choices
                model: win.goals
                delegate: Action {
                    id: choice
                    required property var modelData
                    Layout.fillWidth: true
                    implicitHeight: Math.max(92, contentItem.implicitHeight + 32)
                    flatStyle: true
                    text: modelData.name
                    hint: modelData.description
                    contentItem: RowLayout {
                        spacing: win.narrow ? 12 : 24
                        Symbol {
                            Layout.preferredWidth: win.narrow ? 36 : 58
                            horizontalAlignment: Text.AlignHCenter
                            text: choice.modelData.glyph || "\uf12e"
                            font.pixelSize: 28
                            color: win.mint
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            Copy {
                                Layout.fillWidth: true
                                text: choice.text
                                font.pixelSize: 20
                                font.weight: Font.DemiBold
                            }
                            Copy { Layout.fillWidth: true; text: choice.hint; color: win.muted; maximumLineCount: 2; elide: Text.ElideRight; visible: text !== "" }
                        }
                        Symbol { text: "\uf054"; color: win.muted; Layout.rightMargin: 10 }
                    }
                    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: "#394342"; visible: !choice.activeFocus }
                    onClicked: choose(modelData)
                }
            }
            GridLayout {
                visible: page !== "pick"
                Layout.topMargin: 12
                columns: win.narrow ? 2 : 3
                columnSpacing: 12
                Action { text: "Compilar módulo"; flatStyle: true; glyph: "\uf466"; onClicked: source.open() }
                Action { text: "Node Studio"; flatStyle: true; glyph: "\uf542"; onClicked: bridge.finish("nodes") }
                Action { text: "Python"; flatStyle: true; glyph: "\uf121"; onClicked: bridge.finish("python") }
            }
        }
    }

    Component {
        id: packagesPage
        ColumnLayout {
            readonly property var first: addPackage
            readonly property var roles: ({signal: "Dato del juego", processor: "Filtro", condition: "Condición",
                                           action: "Acción", module: "Efecto", presets: "Plantillas"})
            spacing: 14
            GridLayout {
                Layout.fillWidth: true
                columns: win.narrow ? 1 : 2
                LabelTitle { Layout.fillWidth: true; text: "Módulos instalados" }
                Action {
                    id: addPackage
                    text: "Instalar módulo"
                    glyph: "\uf07c"
                    onClicked: picker.open()
                }
            }
            Copy {
                Layout.fillWidth: true
                visible: text !== ""
                text: [modNotice, ...catalog.warnings].filter(Boolean).join("\n")
                color: win.focusRing
            }
            Repeater {
                model: win.catalog.installed
                delegate: ColumnLayout {
                    id: packageRow
                    required property var modelData
                    Layout.fillWidth: true
                    Rectangle { Layout.fillWidth: true; height: 1; color: "#394342" }
                    GridLayout {
                        Layout.fillWidth: true
                        columns: win.narrow ? 1 : 2
                        columnSpacing: 20
                        ColumnLayout {
                            Layout.fillWidth: true
                            Copy {
                                Layout.fillWidth: true
                                font.weight: Font.DemiBold
                                text: packageRow.modelData.name
                            }
                            Copy {
                                Layout.fillWidth: true
                                color: win.mint
                                text: roles[packageRow.modelData.kind] + " · " + packageRow.modelData.author +
                                      " · " + packageRow.modelData.version
                            }
                            Copy { Layout.fillWidth: true; color: win.muted; text: packageRow.modelData.description }
                        }
                        Action {
                            text: "Desinstalar"
                            glyph: "\uf2ed"
                            Accessible.name: text + " " + packageRow.modelData.name
                            onClicked: { removing = packageRow.modelData; go("removePackage") }
                        }
                    }
                }
            }
        }
    }

    Component {
        id: removePage
        ColumnLayout {
            readonly property var first: cancelRemoval
            spacing: 16
            LabelTitle { Layout.fillWidth: true; text: "¿Desinstalar «" + removing.name + "»?" }
            Copy {
                Layout.fillWidth: true
                color: win.muted
                text: removing.kind === "presets" ?
                      "Se quitarán las plantillas. Los ajustes que ya guardaste en el mando se conservarán." :
                      "Se eliminará la copia del módulo de tu perfil y se detendrán sus efectos. El archivo original se conserva."
            }
            Copy {
                Layout.fillWidth: true
                visible: removing.affected.length > 0
                color: win.focusRing
                text: "Estas ayudas se conservarán desactivadas. Para volver a usarlas, cambia el bloque o reinstala el módulo.\n\n" +
                      removing.affected.join("\n")
            }
            RowLayout {
                Action { id: cancelRemoval; text: "Cancelar"; primary: true; onClicked: win.back() }
                Action { text: "Desinstalar"; glyph: "\uf2ed"; onClicked: uninstallPackage() }
            }
        }
    }

    Component {
        id: keysPage
        ColumnLayout {
            readonly property var first: keys.itemAt(0)
            spacing: 16
            LabelTitle {
                Layout.fillWidth: true
                text: page === "pair" ? "¿Qué botón se pulsará junto con " + draft.name + "?" : "Elegir botón"
            }
            Copy {
                Layout.fillWidth: true
                text: page === "pair" ? "Con una pulsación de " + draft.name + " activarás los dos."
                     : goal.prompt
                color: win.muted
                Layout.bottomMargin: 14
            }
            GridLayout {
                columns: win.narrow ? 2 : 4
                columnSpacing: 14
                rowSpacing: 14
                Layout.fillWidth: true
                Repeater {
                    id: keys
                    model: page === "pair" ? rows.filter(row => draft.partners.includes(row.id)) : rows
                    delegate: Action {
                        required property var modelData
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        implicitHeight: 86
                        text: modelData.name
                        glyph: ["\uf061", "\uf060", "\uf062", "\uf063"][modelData.id] || ""
                        onClicked: selectKey(modelData)
                    }
                }
            }
        }
    }

    component Entry: TextField {
        Layout.fillWidth: true
        implicitHeight: 58
        maximumLength: 80
        color: win.paper
        placeholderTextColor: win.muted
        font.pixelSize: 21
        selectByMouse: true
        leftPadding: 16
        background: Rectangle {
            radius: 10
            color: win.panel
            border.width: parent.activeFocus ? 3 : 1
            border.color: parent.activeFocus ? win.focusRing : "#81939d"
        }
    }

    component Option: Action {
        property bool selected
        Layout.fillWidth: true
        glyph: selected ? "\uf058" : "\uf111"
        primary: selected
        Accessible.role: Accessible.CheckBox
        Accessible.checked: selected
        Accessible.checkable: true
    }

    component Stepper: RowLayout {
        readonly property var first: less ? minus : plus
        required property string label
        required property string value
        required property bool less
        required property bool more
        signal step(int amount)
        Layout.fillWidth: true
        spacing: 10
        Action {
            glyph: "\uf068"
            id: minus
            autoRepeat: true
            Accessible.name: "Reducir " + label
            Accessible.description: value
            enabled: less
            opacity: enabled ? 1 : 0.45
            Layout.preferredWidth: 60
            onClicked: step(-1)
        }
        Copy { Layout.fillWidth: true; text: value; horizontalAlignment: Text.AlignHCenter }
        Action {
            glyph: "\u002b"
            id: plus
            autoRepeat: true
            Accessible.name: "Aumentar " + label
            Accessible.description: value
            enabled: more
            opacity: enabled ? 1 : 0.45
            Layout.preferredWidth: 60
            onClicked: step(1)
        }
    }

    Component {
        id: testPage
        ColumnLayout {
            id: trial
            readonly property var first: key
            property bool pressed: false
            property bool fixedDown: false
            property real progress: 0
            property int count: 0
            property bool paired: false
            spacing: 14
            function reset() {
                bridge.reset(draft)
                count = 0
                pressed = fixedDown = paired = false
                progress = 0
            }
            function tick() {
                let state = bridge.sample(draft.id, key.pressed, key.hovered)
                if (state[0] && !pressed) ++count
                pressed = state[0]
                fixedDown = state[1]
                progress = state[2]
                paired = state[3]
            }
            Component.onCompleted: reset()
            Connections {
                target: win
                function onDraftChanged() { trial.reset() }
                function onActiveChanged() { if (!win.active) trial.reset() }
            }
            Timer { running: win.active; interval: 16; repeat: true; onTriggered: trial.tick() }
            LabelTitle { Layout.fillWidth: true; text: "Prueba tu ayuda de " + draft.name }
            // The controls and live preview communicate the chosen behavior directly.
            GridLayout {
                Layout.fillWidth: true
                Layout.topMargin: 8
                columns: win.narrow ? 1 : 2
                columnSpacing: 32
                rowSpacing: 22
                ColumnLayout {
                    Layout.row: win.narrow ? 1 : 0
                    Layout.column: 0
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    Layout.alignment: Qt.AlignTop
                    spacing: 10
                    Copy { text: "Comportamiento"; font.weight: Font.DemiBold }
                    Option {
                        text: "Mantener pulsado"
                        selected: draft.latch
                        onClicked: change({latch: !draft.latch})
                    }
                    Option {
                        text: "Repetir"
                        selected: draft.repeat
                        onClicked: change({repeat: !draft.repeat})
                    }
                    Stepper {
                        visible: draft.repeat
                        label: "la velocidad"
                        value: draft.rate + (draft.rate === 1 ? " vez por segundo" : " veces por segundo")
                        less: draft.rate > 1
                        more: draft.rate < 30
                        onStep: amount => change({rate: Math.max(1, Math.min(30, draft.rate + amount))})
                    }
                    Option {
                        text: "Permanencia"
                        selected: draft.dwell > 0
                        onClicked: change({dwell: selected ? 0 : 0.6})
                    }
                    Stepper {
                        visible: draft.dwell > 0
                        label: "la espera"
                        value: "Esperar " + seconds(draft.dwell)
                        less: draft.dwell > 0.2
                        more: draft.dwell < 2
                        onStep: amount => change({dwell: Math.max(0.2, Math.min(2, Math.round((draft.dwell + 0.1 * amount) * 100) / 100))})
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Action {
                            Layout.fillWidth: true
                            primary: draft.other >= 0
                            text: primary ? "También pulsar " + nameOf(draft.other) : "Añadir otro botón"
                            glyph: primary ? "\uf11b" : "\u002b"
                            onClicked: { choosingExtra = true; go("pair") }
                        }
                        Action {
                            visible: draft.other >= 0
                            glyph: "\uf00d"
                            Accessible.name: "Quitar el segundo botón"
                            Layout.preferredWidth: 60
                            onClicked: change({other: -1})
                        }
                    }
                }
                ColumnLayout {
                    Layout.row: 0
                    Layout.column: win.narrow ? 0 : 1
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    Layout.alignment: Qt.AlignTop
                    spacing: 12
                    Copy { text: "Vista previa"; font.weight: Font.DemiBold }
                    Action {
                        id: key
                        text: draft.name
                        Accessible.name: "Probar " + draft.name
                        hint: describe(draft)
                        Layout.fillWidth: true
                        implicitHeight: 118
                        primary: trial.fixedDown || (trial.pressed && !draft.repeat)
                        onPressedChanged: if (visible && win.active) trial.tick()
                        contentItem: LabelTitle {
                            text: key.text
                            color: key.foreground
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                        Rectangle {
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: 9
                            x: 10
                            width: (key.width - 20) * trial.progress
                            height: 6
                            radius: 3
                            color: key.primary ? win.ink : win.mint
                        }
                    }
                    Copy {
                        Layout.fillWidth: true
                        color: win.mint
                        Accessible.role: Accessible.StaticText
                        Accessible.name: text
                        text: trial.fixedDown ? "Fijado · pulsa para soltar" :
                              trial.pressed && !draft.repeat ? (trial.paired ? "Ambos pulsados" : "Pulsado") :
                              draft.repeat && key.pressed ? "Repitiendo pulsaciones" :
                              trial.progress > 0 && trial.progress < 1 ? "Esperando…" :
                              trial.count > 0 ? "Suelto" : "Prueba el botón de arriba."
                    }
                    Copy {
                        Layout.fillWidth: true
                        text: "Pulsaciones de " + draft.name + (draft.other >= 0 ? " y " + nameOf(draft.other) : "") + "   " + trial.count
                    }
                    Action { Layout.fillWidth: true; text: "Reiniciar prueba"; glyph: "\uf2f9"; onClicked: trial.reset() }
                    Copy {
                        Layout.fillWidth: true
                        color: win.muted
                        visible: draft.dwell > 0 && !pad
                        text: "Al guardar se mostrará el mando en pantalla."
                    }
                }
            }
            Copy {
                Layout.fillWidth: true
                visible: draft.saved && !editing
                color: win.focusRing
                text: "Ayuda actual de " + draft.name + " · " + summary(lookup(draft.id))
            }
        }
    }

    Component {
        id: modulePage
        ColumnLayout {
            readonly property var first: fields.count ? fields.itemAt(0).control : activate
            spacing: 16
            LabelTitle { Layout.fillWidth: true; text: selectedMod.name }
            Copy { Layout.fillWidth: true; text: selectedMod.description; color: win.muted }
            Copy {
                Layout.fillWidth: true
                text: selectedMod.author + " · " + selectedMod.version
                color: win.muted
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }
            Copy { Layout.fillWidth: true; visible: text !== ""; text: selectedMod.error; color: win.focusRing }
            Repeater {
                id: fields
                model: selectedMod.fields
                delegate: ColumnLayout {
                    id: field
                    required property var modelData
                    readonly property var value: win.settings[modelData.key]
                    readonly property var control: modelData.type === "bool" ? toggle :
                                                   modelData.type === "int" ? stepper.first :
                                                   modelData.type === "text" ? entryText : options.itemAt(0)
                    Layout.fillWidth: true
                    spacing: 10
                    Rectangle { Layout.fillWidth: true; height: 1; color: "#394342" }
                    Copy {
                        Layout.fillWidth: true
                        visible: field.modelData.type !== "bool"
                        text: field.modelData.label
                        font.weight: Font.DemiBold
                    }
                    Option {
                        id: toggle
                        visible: field.modelData.type === "bool"
                        selected: field.value === true
                        text: field.modelData.label
                        onClicked: setValue(field.modelData.key, !selected)
                    }
                    Stepper {
                        id: stepper
                        visible: field.modelData.type === "int"
                        label: field.modelData.label
                        value: String(field.value)
                        less: visible && field.value > field.modelData.min
                        more: visible && field.value < field.modelData.max
                        onStep: amount => setValue(field.modelData.key, field.value + amount)
                    }
                    Entry {
                        id: entryText
                        visible: field.modelData.type === "text"
                        Accessible.name: field.modelData.label
                        maximumLength: field.modelData.limit || 80
                        text: visible ? field.value : ""
                        onTextEdited: setValue(field.modelData.key, text)
                    }
                    GridLayout {
                        visible: field.modelData.type === "choice"
                        Layout.fillWidth: true
                        columns: win.narrow ? 1 : field.modelData.choices && field.modelData.choices.length > 3 ? 4 : 2
                        columnSpacing: 12
                        rowSpacing: 10
                        Repeater {
                            id: options
                            model: field.modelData.choices || []
                            delegate: Option {
                                required property string modelData
                                Layout.preferredWidth: 1
                                text: modelData
                                selected: field.value === modelData
                                hint: field.modelData.label
                                onClicked: setValue(field.modelData.key, modelData)
                            }
                        }
                    }
                }
            }
            Copy {
                Layout.fillWidth: true
                Layout.topMargin: 12
                visible: modOrigin !== "rule"
                text: "Este módulo ejecuta Python con acceso a tu equipo y a la partida. Actívalo solo si confías en su origen."
                color: win.focusRing
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }
            Copy { Layout.fillWidth: true; visible: text !== ""; text: feedback; color: win.focusRing }
            GridLayout {
                columns: win.narrow ? 1 : 2
                columnSpacing: 12
                Action {
                    id: activate
                    primary: true
                    text: selectedMod.kind === "signal" ? "Elegir filtro" :
                          modOrigin === "rule" ? (recipe.pickingCondition ? "Usar condición" : "Usar acción") :
                          selectedMod.enabled ? "Guardar cambios" : "Confiar y activar"
                    hint: modOrigin === "rule" ? "Volver a la combinación" : "Ejecuta código Python de " + selectedMod.author
                    onClicked: {
                        if (modOrigin === "rule") acceptBlock()
                        else applyModule(selectedMod, settings, true)
                    }
                }
                Action {
                    visible: modOrigin === "rule"
                    text: "Elegir otro bloque"
                    onClicked: pickBlock(recipe.position)
                }
            }
        }
    }

    Component {
        id: rulePage
        ColumnLayout {
            readonly property var first: board.first
            readonly property string summary: board.summary
            spacing: 12
            GridLayout {
                columns: win.narrow ? 1 : 2
                Layout.fillWidth: true
                columnSpacing: 12
                visible: recipe.sources.length > 0 && board.editing
                Entry {
                    visible: recipe.targets.length > 0
                    Layout.preferredWidth: 1
                    Accessible.name: "Nombre de la ayuda, opcional"
                    placeholderText: recipe.autoName || "Nombre de la ayuda (opcional)"
                    text: recipe.name
                    onTextEdited: recipe.name = text
                    onActiveFocusChanged: if (activeFocus) win.reveal(this)
                }
                RowLayout {
                    Layout.fillWidth: win.narrow
                    spacing: 8
                    Action {
                        visible: !win.narrow
                        text: board.mapView ? "Ver lista" : "Ver mapa"
                        glyph: board.mapView ? "\uf03a" : "\uf126"
                        onClicked: recipe.listMode = !recipe.listMode
                    }
                    Action {
                        visible: recipe.history.length > 0
                        text: "Deshacer"
                        glyph: "\uf2ea"
                        flatStyle: true
                        onClicked: {
                            recipe.undo()
                            board.focusBoard()
                        }
                    }
                    Item { visible: win.narrow; Layout.fillWidth: true }
                    Action {
                        visible: !recipe.problem
                        text: "Probar"
                        glyph: "\uf04b"
                        hint: "Simular las conexiones sin ejecutar los módulos"
                        onClicked: {
                            recipe.simulate()
                            board.focusBoard()
                        }
                    }
                }
            }
            RuleBoard {
                id: board
                host: win
                draft: recipe
                Layout.fillWidth: true
            }
            Copy {
                Layout.fillWidth: true
                visible: recipe.targets.length > 0 && !recipe.wiring && !recipe.testing && recipe.authors !== ""
                color: win.muted
                text: "Módulos de " + recipe.authors
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }
        }
    }

    Component {
        id: listPage
        ColumnLayout {
            readonly property var first: add
            spacing: 16
            RowLayout {
                Layout.fillWidth: true
                LabelTitle { Layout.fillWidth: true; text: "Mis ayudas" }
                Action {
                    id: add
                    text: "Crear ayuda"
                    glyph: "\u002b"
                    primary: true
                    onClicked: { fromList = true; editing = false; go("goals") }
                }
            }
            Copy {
                Layout.fillWidth: true
                visible: !(saved.length || savedMods.length || catalog.rules.length)
                text: saved.length || savedMods.length || catalog.rules.length ? "" :
                         "Todavía no tienes ayudas."
                color: win.muted
            }
            Repeater {
                model: win.catalog.rules.concat(win.savedMods)
                delegate: ColumnLayout {
                    id: modRow
                    required property var modelData
                    readonly property bool rule: modelData.blocks !== undefined
                    Layout.fillWidth: true
                    Rectangle { Layout.fillWidth: true; height: 1; color: "#394342" }
                    GridLayout {
                        Layout.fillWidth: true
                        columns: win.narrow ? 1 : 2
                        Copy {
                            Layout.fillWidth: true
                            color: modRow.modelData.enabled ? win.mint : win.paper
                            text: modRow.modelData.name + (modRow.modelData.enabled ? "   ·   Activa" : "   ·   Inactiva")
                            Accessible.role: Accessible.StaticText
                            Accessible.name: text
                        }
                        RowLayout {
                            Action {
                                visible: modRow.modelData.enabled
                                text: "Desactivar"
                                Accessible.name: text + " " + modRow.modelData.name
                                onClicked: {
                                    if (modRow.rule) finishRule(bridge.disableRule(modRow.modelData.id, false), "Combinación desactivada.")
                                    else applyModule(modRow.modelData, modRow.modelData.values, false)
                                }
                            }
                            Action {
                                text: modRow.modelData.enabled ? "Editar" : "Revisar y activar"
                                Accessible.name: text + " " + modRow.modelData.name
                                onClicked: {
                                    if (modRow.rule) beginRule(modRow.modelData)
                                    else choose(modRow.modelData)
                                }
                            }
                        }
                    }
                    Copy {
                        Layout.fillWidth: true
                        visible: text !== ""
                        color: win.muted
                        text: modRow.modelData.readings?.length ? "Última lectura de la partida\n" + modRow.modelData.readings.join("\n") : ""
                    }
                    Copy {
                        Layout.fillWidth: true
                        visible: text !== ""
                        color: win.focusRing
                        text: modRow.modelData.error
                    }
                }
            }
            Repeater {
                model: win.saved
                delegate: ColumnLayout {
                    id: entry
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: 12
                    Rectangle { Layout.fillWidth: true; height: 1; color: "#394342" }
                    GridLayout {
                        Layout.fillWidth: true
                        columns: win.narrow ? 1 : 2
                        columnSpacing: 22
                        ColumnLayout {
                            Layout.fillWidth: true
                            Copy {
                                Layout.fillWidth: true
                                text: entry.modelData.name + (entry.modelData.enabled ? "   ·   Activa" : "   ·   Inactiva")
                                font.pixelSize: 20
                                font.weight: Font.DemiBold
                                color: entry.modelData.enabled ? win.mint : win.paper
                            }
                            Copy { Layout.fillWidth: true; text: summary(entry.modelData); color: win.muted }
                        }
                        RowLayout {
                            spacing: 12
                            Action {
                                text: entry.modelData.enabled ? "Desactivar" : "Activar"
                                Accessible.name: text + " ayuda de " + entry.modelData.name
                                onClicked: {
                                    let row = Object.assign({}, entry.modelData, {enabled: !entry.modelData.enabled})
                                    commit(row, "Ayuda de " + row.name + (row.enabled ? " activada." : " desactivada."))
                                }
                            }
                            Action {
                                text: "Editar"
                                glyph: "\uf304"
                                Accessible.name: "Editar ayuda de " + entry.modelData.name
                                hint: summary(entry.modelData)
                                onClicked: start(entry.modelData)
                            }
                        }
                    }
                }
            }
        }
    }

    footer: ColumnLayout {
        width: win.width
        spacing: 12
        visible: page === "test" || page === "list" || (page === "rule" && (recipe.targets.length > 0 || recipe.key !== ""))
        Copy {
            Layout.alignment: Qt.AlignHCenter
            Layout.maximumWidth: win.width - 40
            visible: text !== ""
            font.pixelSize: win.narrow ? 18 : 20
            color: win.focusRing
            Accessible.role: Accessible.StaticText
            Accessible.name: text
            text: confirm === "deleteRule" ? "¿Eliminar esta combinación de todos los juegos?" :
                  page === "rule" ? (recipe.testing ? (win.narrow ? body.item?.summary || "" : "") : recipe.wiring ?
                      (recipe.selected.length ? "" : "Elige al menos una condición.") :
                      (feedback || (recipe.problem ? "" : "Activa solo módulos de confianza. Su código tiene acceso a tu equipo."))) :
                  confirm === "replace" ? "¿Sustituir la ayuda actual de " + draft.name + "?" :
                  confirm === "remove" ? "¿Eliminar la ayuda de " + draft.name + " de todos los juegos?" : feedback
        }
        RowLayout {
            id: bottom
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: Math.min(940, win.width - 48)
            Layout.maximumWidth: Math.min(940, win.width - 48)
            Layout.bottomMargin: 18
            spacing: 10
            Action {
                visible: page === "rule" && recipe.key !== "" && !recipe.wiring && !recipe.testing
                text: confirm === "deleteRule" ? "Cancelar" : "Eliminar"
                onClicked: confirm = confirm === "deleteRule" ? "" : "deleteRule"
            }
            Action {
                visible: page === "rule" && recipe.wiring
                text: "Cancelar"
                onClicked: win.back()
            }
            Action {
                visible: page === "list" && previous !== null
                text: "Deshacer"
                glyph: "\uf2ea"
                onClicked: commit(previous.row, "Se ha deshecho el último cambio.", true)
            }
            Action {
                visible: page === "test" && (editing || confirm !== "")
                text: confirm ? "Cancelar" : "Eliminar"
                onClicked: { if (confirm) confirm = ""; else removeDraft() }
            }
            Item { Layout.fillWidth: true }
            Action {
                primary: true
                visible: page !== "rule" || confirm === "deleteRule" ||
                         (recipe.wiring ? recipe.selected.length > 0 : !recipe.problem)
                enabled: page !== "test" || draft.latch || draft.repeat || draft.dwell > 0 || draft.other >= 0
                opacity: enabled ? 1 : 0.55
                text: page === "list" ? (playing ? "Volver al juego" : "Ir a la biblioteca") :
                      confirm === "replace" ? "Sí, sustituir" : (confirm === "remove" || confirm === "deleteRule") ? "Sí, eliminar" :
                      page === "rule" && recipe.wiring ? "Conectar" :
                      page === "rule" && recipe.testing ? "Volver a editar" :
                      !enabled ? "Elige un ajuste" : "Guardar y activar"
                glyph: page === "list" ? "\uf04b" : "\uf00c"
                onClicked: {
                    if (page === "list") bridge.finish("play")
                    else if (confirm === "deleteRule")
                        finishRule(bridge.disableRule(recipe.key, true), "Combinación eliminada.")
                    else if (page === "rule" && recipe.testing) win.back()
                    else if (page === "rule" && recipe.wiring) {
                        recipe.applyLinks()
                        Qt.callLater(focusFirst)
                    }
                    else if (page === "rule") saveRule()
                    else if (confirm === "remove") removeDraft()
                    else saveDraft()
                }
            }
        }
    }
}
