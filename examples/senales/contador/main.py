def read(api, settings):
    if api.cartridge.get_cartridge_title() != settings["title"]:
        return None
    address = settings["address"]
    if len(address) != 4 or any(c not in "0123456789abcdefABCDEF" for c in address):
        raise ValueError("Escribe cuatro dígitos hexadecimales para la dirección.")
    return api.memory.read_byte(int(address, 16))
