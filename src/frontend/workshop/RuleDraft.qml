import QtQuick

QtObject {
    required property var modules
    property string key: ""
    property string name: ""
    property string savedName: ""
    property var blocks: []
    property int position: 0
    property var history: []
    property bool listMode: false
    property int linking: -1
    property var selected: []
    property bool together: false
    property bool testing: false
    property var simulated: []

    property var pendingSignal: null
    readonly property var conditions: modules.filter(item => item.kind === "condition" || item.kind === "signal")
    readonly property var actions: modules.filter(item => item.kind === "action" || item.kind === "module")
    readonly property string authors: {
        const names = new Set()
        for (const block of blocks) {
            const item = find(block)
            const filter = block.processor && find(block.processor)
            if (item) names.add(item.author)
            if (filter) names.add(filter.author)
        }
        return Array.from(names).join(", ")
    }
    readonly property var sources: blocks.filter(block => block.inputs === undefined)
    readonly property var targets: blocks.slice(sources.length)
    readonly property bool pickingCondition: position < sources.length || !sources.length
    readonly property var choices: pendingSignal ?
        modules.filter(item => item.kind === "processor" && item.input === find(pendingSignal)?.output) :
        pickingCondition ? conditions :
        actions.filter(item => item.kind === "action" || !blocks.some((b, i) => b.id === item.id && i !== position))
    readonly property bool canAdd: sources.length > 0 && targets.length < 16
    readonly property string autoName: targets.length ? inputsText(targets[0]) + " · " + describe(targets[0]) : ""
    readonly property bool wiring: linking >= 0
    readonly property bool changed: history.length > 0 || name !== savedName
    readonly property string problem: connectionProblem()

    function connectionProblem() {
        if (!targets.length) return "Añade una acción para completar la ayuda."
        for (const action of targets) {
            if (!action.inputs.length || action.inputs.some(i => !sources[i]))
                return "Elige qué activa «" + describe(action) + "»."
        }
        const unused = sources.findIndex((_, i) => !targets.some(action => action.inputs.includes(i)))
        return unused < 0 ? "" : "Para conectar «" + describe(sources[unused]) + "», pulsa el botón de enlace bajo la acción que quieras activar."
    }

    function inputsText(action) {
        return action.inputs.map(i => sources[i] ? describe(sources[i]) : "Falta una condición")
                     .join(action.match === "all" ? " y " : " o ")
    }

    function begin(rule) {
        key = rule ? rule.id : ""
        savedName = rule ? rule.name : ""
        name = savedName
        const saved = rule ? rule.blocks : []
        blocks = saved.some(b => b.inputs !== undefined) ? saved.slice() :
            saved.map((b, i) => i ? Object.assign({}, b, {inputs: [0], match: "any"}) : b)
        history = []
        pendingSignal = null
        linking = -1
        testing = false
        position = 0
    }

    function find(block) {
        return modules.find(item => item.id === block.id)
    }

    function describe(block) {
        return block.processor ? phrase(block) + " · " + phrase(block.processor) : phrase(block)
    }

    function phrase(block) {
        const item = find(block)
        if (!item) return "Falta el módulo " + block.id
        if (item.digest !== block.digest) return item.name + " · Revisa la versión nueva"
        if (item.summary) {
            return item.summary.replace(/\{(\w+)\}/g, (_, key) => {
                const value = block.values[key]
                return typeof value === "boolean" ? (value ? "Sí" : "No") : String(value)
            })
        }
        const details = item.fields.map(field => {
            const value = block.values[field.key]
            if (field.type === "bool") return value ? field.label : ""
            if (field.type === "int") return field.label + " " + value
            return value
        }).filter(Boolean)
        return [item.name, ...details].join(" · ")
    }

    function put(item, values) {
        let block = {id: item.id, digest: item.digest, values: Object.assign({}, values)}
        if (item.kind === "signal") {
            pendingSignal = block
            return
        }
        if (item.kind === "processor") {
            block = Object.assign({}, pendingSignal, {processor: block})
            pendingSignal = null
        }
        const next = blocks.slice()
        if (position === -1) {
            next.splice(sources.length, 0, block)
        } else {
            if (!pickingCondition) {
                const old = blocks[position]
                block.inputs = old ? old.inputs : sources.length === 1 ? [0] : []
                block.match = old ? old.match : "any"
            }
            next[position] = block
        }
        change(next)
        if (block.inputs && !block.inputs.length) connectAction(position - sources.length)
    }

    function change(next) {
        history = history.slice(-29).concat([blocks])
        blocks = next
    }

    function undo() {
        if (!history.length || wiring || testing) return
        blocks = history[history.length - 1]
        history = history.slice(0, -1)
    }

    function connectAction(index) {
        const target = targets[index]
        selected = target.inputs.filter(i => sources[i])
        together = target.match === "all"
        linking = index
    }

    function toggleSource(index) {
        if (testing) {
            simulated = simulated.map((state, i) => index === i ? !state : state)
        } else if (wiring) {
            selected = selected.includes(index) ? selected.filter(i => i !== index) :
                       selected.concat(index).sort((a, b) => a - b)
        }
    }

    function applyLinks() {
        if (!wiring || !selected.length) return
        const next = blocks.slice()
        next[sources.length + linking] = Object.assign({}, targets[linking], {
            inputs: selected, match: together && selected.length > 1 ? "all" : "any"
        })
        linking = -1
        change(next)
    }

    function simulate() {
        simulated = sources.map(() => false)
        testing = true
    }

    function remove(index) {
        if (index >= sources.length) {
            change(blocks.filter((_, i) => i !== index))
        } else if (sources.length > 1) {
            const remaining = sources.filter((_, i) => i !== index)
            change(remaining.concat(targets.map(action => Object.assign({}, action, {
                inputs: action.inputs.filter(i => i !== index).map(i => i > index ? i - 1 : i)
            }))))
        }
    }

    function moveUp(index) {
        if (index <= sources.length) return
        const next = blocks.slice()
        next.splice(index - 1, 0, next.splice(index, 1)[0])
        change(next)
    }
}
