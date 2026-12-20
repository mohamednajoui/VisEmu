BGP = 0xFF47


def start(api, settings):
    global memory, invert, applied, original
    memory = api.memory
    invert = settings["mode"] == "Invertidos"
    applied = None
    original = memory.read_byte(BGP)
    on_frame()
    if settings["notify"]:
        api.ui.toast(settings["mode"], "Tonos del fondo")


def on_frame():
    global original, applied
    palette = memory.read_byte(BGP)
    if palette == applied:
        return
    original = palette
    # Cada par de bits indica un tono. Conservar el bit alto duplica el contraste.
    high = palette & 0xAA
    applied = palette ^ 0xFF if invert else high | (high >> 1)
    memory.write_byte(BGP, applied)


def stop():
    if memory.read_byte(BGP) == applied:
        memory.write_byte(BGP, original)
