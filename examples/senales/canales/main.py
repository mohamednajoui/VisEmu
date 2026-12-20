def read(api, settings):
    return (api.memory.read_byte(0xFF26) & 0x0F).bit_count()
