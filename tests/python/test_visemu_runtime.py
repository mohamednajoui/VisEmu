"""
Test suite de ejecución para la biblioteca visemu.
Ejecutado por el motor de pruebas de VisEmu con el intérprete de Python embebido
y compatible con 'python -m unittest discover'.
Valida cada submódulo, operaciones normales, límites y casos de error.
"""
import ast
from pathlib import Path
import unittest
import time
try:
    import visemu
    import numpy as np
    HAS_VISEMU = True
except ImportError:
    visemu = None
    np = None
    HAS_VISEMU = False


def run_tests():
    """Ejecución directa dentro del host C++ embebido."""
    if not HAS_VISEMU:
        raise RuntimeError("El módulo visemu no está disponible en este intérprete.")

    def assert_eq(actual, expected, msg=""):
        assert actual == expected, f"{msg}: esperado {expected!r}, obtenido {actual!r}"

    def assert_true(cond, msg=""):
        assert bool(cond), f"{msg}: condición falsa ({cond!r})"

    visemu.system.log("=== INICIANDO SUITE DE TESTS DE VISEMU RUNTIME ===")

    import tremu
    assert tremu is visemu
    stub = ast.parse(Path("visemu.pyi").read_text(encoding="utf-8"))
    for cls in stub.body:
        if not isinstance(cls, ast.ClassDef):
            continue
        name = cls.name.removeprefix("_").lower()
        module = getattr(visemu, name)
        expected = {fn.name for fn in cls.body if isinstance(fn, ast.FunctionDef)}
        actual = {key for key in dir(module) if not key.startswith("_") and callable(getattr(module, key))}
        assert expected == actual, f"{name}: discrepancia con visemu.pyi {expected ^ actual}"

    # 1. Comprobación de Submódulos
    submodules = [
        "system", "cpu", "memory", "video", "audio", "ppu",
        "cartridge", "input", "timer", "cheats", "drawing",
        "settings", "ui", "debug"
    ]
    for sub in submodules:
        assert hasattr(visemu, sub), f"Falta el submódulo visemu.{sub}"
    visemu.system.log("[TEST] Todos los 14 submódulos verificados.")

    buttons = visemu.input.get_input_state()
    assert len(buttons) == 8 and all(isinstance(state, bool) for state in buttons.values())

    # 2. Submódulo System
    version = visemu.system.version()
    assert isinstance(version, str) and len(version) > 0, "Versión inválida"
    visemu.system.set_speed(2.0)
    assert abs(visemu.system.get_speed() - 2.0) < 0.01, "Fallo al fijar velocidad"
    visemu.system.set_speed(1.0)

    # Estado de pausa real
    assert visemu.system.is_paused() is False, "Inicialmente no debe estar pausado"
    visemu.system.pause()
    assert visemu.system.is_paused() is True, "Debe informar True tras llamar a pause()"
    visemu.system.resume()
    assert visemu.system.is_paused() is False, "Debe informar False tras llamar a resume()"
    visemu.system.toggle_pause()
    assert visemu.system.is_paused() is True, "Debe informar True tras primer toggle_pause()"
    visemu.system.toggle_pause()
    assert visemu.system.is_paused() is False, "Debe informar False tras segundo toggle_pause()"

    # Hooks y Callbacks de Sistema (Composicion, Tokens, Cancelacion y Ciclo de Vida)
    frame_events = []
    t_frame1 = visemu.system.on_frame(lambda: frame_events.append(1))
    t_frame2 = visemu.system.on_frame(lambda: frame_events.append(2))
    t_frame3 = visemu.system.on_frame(lambda: frame_events.append(3))
    assert isinstance(t_frame1, int) and t_frame1 > 0, "Token de frame 1 invalido"
    assert isinstance(t_frame2, int) and t_frame2 > 0, "Token de frame 2 invalido"
    assert isinstance(t_frame3, int) and t_frame3 > 0, "Token de frame 3 invalido"
    assert t_frame1 != t_frame2 and t_frame2 != t_frame3, "Tokens de frame deben ser unicos"

    assert visemu.system.unregister_on_frame(t_frame2) is True, "unregister_on_frame debe devolver True al eliminar callback existente"
    assert visemu.system.unregister_on_frame(t_frame2) is False, "unregister_on_frame debe devolver False al intentar eliminar token ya borrado"
    assert visemu.system.unregister_on_frame(999999) is False, "unregister_on_frame inexistente debe devolver False"
    visemu.system.clear_frame_callbacks()

    # Callbacks on_start: NO deben ejecutarse inmediatamente al registrarse
    start_calls = []
    t_start1 = visemu.system.on_start(lambda: start_calls.append("start1"))
    t_start2 = visemu.system.on_start(lambda: start_calls.append("start2"))
    assert isinstance(t_start1, int) and t_start1 > 0, "Token de start 1 invalido"
    assert isinstance(t_start2, int) and t_start2 > 0, "Token de start 2 invalido"
    assert t_start1 != t_start2, "Tokens de start deben ser unicos"
    assert len(start_calls) == 0, "on_start no debe invocar el callback inmediatamente durante el registro"

    assert visemu.system.unregister_on_start(t_start1) is True, "unregister_on_start debe devolver True"
    assert visemu.system.unregister_on_start(t_start1) is False, "unregister_on_start token inexistente debe devolver False"
    visemu.system.clear_start_callbacks()

    # Hooks de Scanline y Serial con Tokens y Desregistro selectivo
    scan_lines_received = []
    t_scan1 = visemu.system.on_scanline(144, lambda l: scan_lines_received.append(l))
    assert isinstance(t_scan1, int) and t_scan1 > 0, "Token de scanline invalido"
    assert visemu.system.unregister_on_scanline(t_scan1) is True, "unregister_on_scanline debe devolver True"
    assert visemu.system.unregister_on_scanline(t_scan1) is False, "unregister_on_scanline repetido debe devolver False"
    visemu.system.clear_scanline_callbacks()

    serial_bytes_received = []
    t_ser1 = visemu.system.on_serial(lambda b: serial_bytes_received.append(b))
    assert isinstance(t_ser1, int) and t_ser1 > 0, "Token de serial invalido"
    assert visemu.system.unregister_on_serial(t_ser1) is True, "unregister_on_serial debe devolver True"
    assert visemu.system.unregister_on_serial(t_ser1) is False, "unregister_on_serial repetido debe devolver False"
    visemu.system.clear_serial_callbacks()

    visemu.system.log("[TEST] Submódulo system verificado.")

    # 3. Submódulo Memory (Lectura, Escritura, 16 bits, Strings, Bloques y Watchpoints)
    visemu.memory.write_byte(0xC000, 0xAB)
    val = visemu.memory.read_byte(0xC000)
    assert val == 0xAB, f"Fallo al leer byte: esperado 0xAB, obtenido 0x{val:02X}"

    visemu.memory.write_word(0xC010, 0x1234)
    val16 = visemu.memory.read_word(0xC010)
    assert val16 == 0x1234, f"Fallo al leer palabra 16 bits: esperado 0x1234, obtenido 0x{val16:04X}"

    # Inmediata coherencia de escrituras de strings, ints y bloques
    visemu.memory.write_string(0xC030, "VISEMU_TEST")
    s_read = visemu.memory.read_string(0xC030, 11)
    assert s_read == "VISEMU_TEST", f"Fallo en write_string/read_string: '{s_read}'"

    visemu.memory.write_int16(0xC040, 0x5678)
    assert visemu.memory.read_int16(0xC040) == 0x5678, "Fallo en write_int16/read_int16"

    visemu.memory.write_bytes(0xC050, b"\x01\x02\x03\x04")
    assert visemu.memory.read_bytes(0xC050, 4) == b"\x01\x02\x03\x04", "Fallo en write_bytes/read_bytes"

    # Manipulación de bits individuales (0..7)
    visemu.memory.write_byte(0xC020, 0x00)
    visemu.memory.write_bit(0xC020, 3, True)
    assert visemu.memory.read_bit(0xC020, 3) is True, "Bit 3 debería ser 1"
    assert visemu.memory.read_byte(0xC020) == 0x08, "Byte debería ser 0x08"
    visemu.memory.write_bit(0xC020, 3, False)
    assert visemu.memory.read_bit(0xC020, 3) is False, "Bit 3 debería ser 0"
    assert visemu.memory.read_byte(0xC020) == 0x00, "Byte debería ser 0x00"

    # Caso de error: bit fuera de rango (8)
    try:
        visemu.memory.read_bit(0xC020, 8)
        assert False, "Debe lanzar excepción al leer bit > 7"
    except (ValueError, IndexError):
        pass

    # Verificación de Watchpoint con Callback en tiempo real
    nested = []

    def rewrite(address, is_write, value, pc):
        nested.append(value)
        visemu.memory.write_byte(address, value + 1)

    visemu.memory.add_write_watchpoint(0xC05F, rewrite)
    visemu.memory.write_byte(0xC05F, 7)
    assert nested == [7], "Una escritura desde el callback no debe invocarlo recursivamente"
    visemu.memory.clear_watchpoints()

    watch_hits = []
    def on_wp(addr, is_write, val, pc):
        watch_hits.append((addr, is_write, val, pc))

    visemu.memory.add_write_watchpoint(0xC060, on_wp)
    visemu.memory.write_byte(0xC060, 0xFE)
    assert len(watch_hits) > 0, "El callback de write watchpoint debió dispararse"
    assert watch_hits[-1][0] == 0xC060, "Dirección de watchpoint incorrecta"
    assert watch_hits[-1][1] is True, "Debe ser marcado como write"
    assert watch_hits[-1][2] == 0xFE, "Valor escrito en watchpoint incorrecto"
    visemu.memory.clear_watchpoints()

    # Verificación del Watchdog de Watchpoints: callback lento (>5ms) debe ser desactivado
    slow_wp_hits = []
    def on_slow_wp(addr, is_write, val, pc):
        slow_wp_hits.append(addr)
        time.sleep(0.006)

    visemu.memory.add_write_watchpoint(0xC070, on_slow_wp)
    visemu.memory.write_byte(0xC070, 0x11)
    assert len(slow_wp_hits) == 1, "La primera llamada debió ocurrir"
    visemu.memory.write_byte(0xC070, 0x22)
    assert len(slow_wp_hits) == 1, "El watchdog debió desactivar el watchpoint lento tras exceder presupuesto"
    visemu.memory.clear_watchpoints()

    # Callback con excepción en tiempo de ejecución no debe tumbar el emulador
    def on_throwing_wp(addr, is_write, val, pc):
        raise RuntimeError("Test watchpoint exception")

    visemu.memory.add_write_watchpoint(0xC072, on_throwing_wp)
    visemu.memory.write_byte(0xC072, 0x33)
    visemu.memory.clear_watchpoints()

    visemu.system.log("[TEST] Submódulo memory verificado con round-trip, coherencia y watchpoints reales.")

    # 4. Submódulo CPU
    regs = visemu.cpu.get_cpu_registers()
    for reg in ['A', 'B', 'C', 'D', 'E', 'H', 'L', 'SP', 'PC']:
        assert reg in regs, f"Falta registro {reg} en dict"

    visemu.cpu.set_cpu_registers(a=0x55, b=0xAA)
    regs2 = visemu.cpu.get_cpu_registers()
    assert regs2['A'] == 0x55 and regs2['B'] == 0xAA, "Fallo al escribir registros A y B"
    assert visemu.cpu.get_cpu_register("A") == 0x55, "Fallo en get_cpu_register('A')"

    visemu.cpu.set_cpu_flag("Z", True)
    assert visemu.cpu.get_cpu_flag("Z") is True, "Fallo en flag Z"
    visemu.cpu.set_cpu_flag("Z", False)
    assert visemu.cpu.get_cpu_flag("Z") is False, "Fallo al limpiar flag Z"

    dis = visemu.cpu.disassemble(0x0100)
    assert isinstance(dis, str) and len(dis) > 0, "Fallo en disassemble()"

    # Verificación de disassemble_range con longitudes de instrucción variables (sin solapamiento)
    visemu.memory.write_bytes(0xC100, b"\x00\x01\x34\x12\x06\x55\xC3\x00\x01")
    range_dis = visemu.cpu.disassemble_range(0xC100, 4)
    assert len(range_dis) == 4, f"Se esperaban 4 instrucciones, obtenidas {len(range_dis)}"
    assert "$C100: NOP" in range_dis[0], f"Instrucción 0 errónea: {range_dis[0]}"
    assert "$C101: LD BC, $1234" in range_dis[1], f"Instrucción 1 errónea: {range_dis[1]}"
    assert "$C104: LD B, $55" in range_dis[2], f"Instrucción 2 errónea (debe estar en $C104 tras avanzar 3 bytes): {range_dis[2]}"
    assert "$C106: JP $0100" in range_dis[3], f"Instrucción 3 errónea (debe estar en $C106 tras avanzar 2 bytes): {range_dis[3]}"
    assert visemu.cpu.get_instruction_length(0xC100) == 1, "Longitud NOP debe ser 1"
    assert visemu.cpu.get_instruction_length(0xC101) == 3, "Longitud LD BC, nn debe ser 3"
    assert visemu.cpu.get_instruction_length(0xC104) == 2, "Longitud LD B, n debe ser 2"

    visemu.system.log("[TEST] Submódulo cpu verificado.")

    # 5. Submódulo Video & Framebuffer Snapshot Isolation
    fb1 = visemu.video.get_framebuffer()
    assert isinstance(fb1, np.ndarray), "El framebuffer debe ser un numpy.ndarray"
    assert fb1.shape == (144, 160, 4), f"Forma de framebuffer inesperada: {fb1.shape}"
    assert fb1.dtype == np.uint8, "Tipo de dato de framebuffer debe ser uint8"

    # Prueba de aislamiento de snapshot: modificar pixel no debe alterar fb1 ya capturado
    orig_val = int(fb1[0, 0, 0])
    new_val = (orig_val + 50) % 256
    visemu.video.set_pixel(0, 0, new_val, 128, 64, 255)
    fb2 = visemu.video.get_framebuffer()
    assert fb1[0, 0, 0] == orig_val, "fb1 fue mutado por set_pixel o llamadas posteriores (falta de aislamiento de snapshot)!"
    assert fb2[0, 0, 0] == new_val, f"fb2 no refleja el nuevo pixel establecido: {fb2[0, 0, 0]} vs {new_val}"

    # Configuración de paletas y raster
    visemu.video.set_custom_palette(0xFF000000, 0xFF555555, 0xFFAAAAAA, 0xFFFFFFFF)
    visemu.video.set_scanline_scroll_x(10, 3)
    visemu.video.clear_scanline_scroll()
    visemu.video.clear_scanline_palettes()
    visemu.system.log("[TEST] Submódulo video verificado.")

    # 6. Submódulo Audio
    visemu.audio.set_master_volume(0.8)
    vol = visemu.audio.get_master_volume()
    assert abs(vol - 0.8) < 0.05, f"Volumen maestro inesperado: {vol}"

    levels = visemu.audio.get_audio_levels()
    assert all(k in levels for k in ['ch1', 'ch2', 'ch3', 'ch4']), "Faltan canales en audio_levels"

    visemu.audio.set_channel_mute(1, True)
    assert visemu.audio.is_channel_muted(1) is True, "Canal 1 debería estar silenciado"
    visemu.audio.set_channel_mute(1, False)
    assert visemu.audio.is_channel_muted(1) is False, "Canal 1 no debería estar silenciado"

    visemu.audio.play_note(1, 440.0, 0.05)
    empty = visemu.audio.get_audio_waveform(0)
    assert empty.shape == (0,) and empty.dtype == np.float32
    wave1 = visemu.audio.get_audio_waveform(128)
    wave2 = visemu.audio.get_audio_waveform(64)
    assert isinstance(wave1, np.ndarray), "wave1 debe ser ndarray"
    assert wave1.dtype == np.float32, "wave1 debe tener dtype float32"
    assert wave1.shape[0] <= 128, f"Forma de wave1 inesperada: {wave1.shape}"
    assert wave2.shape[0] <= 64, f"Forma de wave2 inesperada: {wave2.shape}"
    visemu.system.log("[TEST] Submódulo audio verificado.")

    # 7. Submódulo PPU & VRAM Tiles (0..383) & Snapshot Isolation
    scroll = visemu.ppu.get_scroll()
    assert all(k in scroll for k in ['scx', 'scy', 'wx', 'wy']), "Faltan claves de scroll"
    visemu.ppu.set_scroll(scx=12, scy=24)
    scroll2 = visemu.ppu.get_scroll()
    assert scroll2['scx'] == 12 and scroll2['scy'] == 24, "Fallo al fijar scroll"

    sprites = visemu.ppu.get_sprites()
    assert isinstance(sprites, list) and len(sprites) == 40, f"Se esperaban 40 sprites OAM, obtenidos {len(sprites)}"

    # Verificación de tiles 0..383 (incluyendo bloque 2: 256..383)
    tile_44_data = bytes([0xAA] * 16)
    visemu.ppu.set_tile_data(44, tile_44_data)

    tile_300_data = bytes([0x55] * 16)
    visemu.ppu.set_tile_data(300, tile_300_data)

    read_44 = visemu.ppu.get_tile_data(44)
    read_300 = visemu.ppu.get_tile_data(300)
    assert read_44 == tile_44_data, "Mosaico 44 corrupto o sobreescrito por 300"
    assert read_300 == tile_300_data, "Mosaico 300 no coincide con lo escrito"
    assert read_44 != read_300, "Mosaico 300 no debe ser idéntico al 44 (error de uint8_t truncation)"

    # Aislamiento de snapshots: llamadas a get_tile no deben mutar arrays previos
    tile_snap1 = visemu.ppu.get_tile(44)
    tile_snap1_copy = np.array(tile_snap1, copy=True)
    tile_snap2 = visemu.ppu.get_tile(300)
    assert np.array_equal(tile_snap1, tile_snap1_copy), "get_tile sobrescribió un buffer estático previo!"
    assert not np.array_equal(tile_snap1, tile_snap2), "tile_snap1 y tile_snap2 no deberían ser idénticos"

    # Aislamiento de mapa de fondo y ventana
    bg1 = visemu.ppu.get_background_map(0)
    bg1_copy = np.array(bg1, copy=True)
    visemu.ppu.set_tile(0, 5, 5, 42)
    bg2 = visemu.ppu.get_background_map(0)
    assert np.array_equal(bg1, bg1_copy), "get_background_map sobrescribió un snapshot previo!"
    assert bg2[5, 5] == 42, "bg2 no refleja el nuevo mosaico colocado con set_tile"

    win_map = visemu.ppu.get_window_map()
    assert win_map.shape == (32, 32), f"Forma de get_window_map inesperada: {win_map.shape}"

    all_tiles = visemu.ppu.get_all_tiles()
    assert all_tiles.shape == (384, 8, 8), f"Dimensiones get_all_tiles incorrectas: {all_tiles.shape}"
    assert not np.array_equal(all_tiles[44], all_tiles[300]), "get_all_tiles() contiene tiles 256..383 truncados y duplicados!"

    # Control de visibilidad de capas case-insensitive
    visemu.ppu.set_layer_visible("BG", False)
    assert visemu.ppu.is_layer_visible("BG") is False, "set_layer_visible('BG', False) no ocultó la capa"
    assert visemu.ppu.is_layer_visible("bg") is False, "is_layer_visible('bg') no reportó el cambio hecho con 'BG'"
    visemu.ppu.set_layer_visible("bg", True)
    assert visemu.ppu.is_layer_visible("BG") is True, "set_layer_visible('bg', True) falló al restaurar"

    visemu.ppu.set_layer_visible("Window", False)
    assert visemu.ppu.is_layer_visible("Window") is False, "set_layer_visible('Window', False) falló"
    assert visemu.ppu.is_layer_visible("window") is False
    visemu.ppu.set_layer_visible("window", True)

    visemu.ppu.set_layer_visible("SPRITES", False)
    assert visemu.ppu.is_layer_visible("SPRITES") is False, "set_layer_visible('SPRITES', False) falló"
    assert visemu.ppu.is_layer_visible("sprites") is False
    visemu.ppu.set_layer_visible("sprites", True)

    visemu.system.log("[TEST] Submódulo ppu verificado (scroll, sprites, mapas y 384 mosaicos reales con snapshots seguros).")

    # 8. Submódulo Timer
    t_state = visemu.timer.get_timer_state()
    assert all(k in t_state for k in ['DIV', 'TIMA', 'TMA', 'TAC']), "Faltan claves en timer_state"
    div = visemu.timer.get_div()
    assert isinstance(div, int), "DIV debe ser entero"
    visemu.timer.set_timer_modulo(0x42)
    assert visemu.timer.get_tma() == 0x42, "get_tma debe devolver 0x42"
    visemu.timer.set_timer_enabled(True)
    assert visemu.timer.is_timer_enabled() is True, "is_timer_enabled debe ser True"
    visemu.timer.set_clock_frequency(262144)
    assert visemu.timer.get_clock_frequency() == 262144, "get_clock_frequency debe ser 262144 Hz"
    assert visemu.timer.is_timer_enabled() is True, "set_clock_frequency debe preservar timer_enabled"
    visemu.timer.set_timer_enabled(False)
    assert visemu.timer.is_timer_enabled() is False, "is_timer_enabled debe ser False"
    assert (visemu.timer.get_tac() & 0x03) == 0x01, "set_timer_enabled debe preservar bits de frecuencia"
    visemu.system.log("[TEST] Submódulo timer verificado.")

    # 9. Submódulo Cartridge & Save States Round-Trip & Banking
    cart_info = visemu.cartridge.get_cartridge_info()
    assert isinstance(cart_info, dict), "cartridge_info debe ser un diccionario"
    assert isinstance(visemu.cartridge.has_cartridge(), bool), "has_cartridge debe devolver bool"
    assert isinstance(visemu.cartridge.has_battery(), bool), "has_battery debe devolver bool"
    chks = visemu.cartridge.verify_rom_checksums()
    assert isinstance(chks, dict), "verify_rom_checksums debe devolver dict"

    visemu.cartridge.set_rom_bank(1)
    assert visemu.cartridge.get_rom_bank() == 1, "set_rom_bank falló"
    visemu.cartridge.set_ram_bank(0)
    assert visemu.cartridge.get_ram_bank() == 0, "set_ram_bank falló"

    # Guardar y restaurar estado
    state_bytes = visemu.system.save_state_bytes()
    assert isinstance(state_bytes, (bytes, bytearray)), "save_state_bytes debe devolver bytes"
    ok_restore = visemu.system.load_state_bytes(state_bytes)
    assert ok_restore is True, "load_state_bytes debe completarse con éxito"
    visemu.system.log("[TEST] Submódulo cartridge y save-state round-trip verificado.")

    # 10. Submódulo Cheats (Named Cheats, Desactivación selectiva y Game Genie)
    visemu.memory.write_byte(0xC080, 42)
    matches = visemu.cheats.search_memory(42, "wram")
    assert 0xC080 in matches, "search_memory debe encontrar 0xC080"

    visemu.cheats.freeze_memory(0xC080, 99)
    assert visemu.cheats.is_memory_frozen(0xC080) is True, "0xC080 debe estar congelada"
    visemu.cheats.unfreeze_memory(0xC080)
    assert visemu.cheats.is_memory_frozen(0xC080) is False, "0xC080 ya no debe estar congelada"

    # Trucos con nombre y desactivación granular (sin borrar todos)
    visemu.cheats.add_freeze_cheat("infinite_lives", 0xC200, 9)
    visemu.cheats.add_freeze_cheat("infinite_ammo", 0xC201, 99)
    named = visemu.cheats.get_named_cheats()
    names = [c["name"] for c in named]
    assert "infinite_lives" in names and "infinite_ammo" in names, "Trucos nombrados no encontrados"

    # Desactivar solo infinite_lives
    visemu.cheats.disable_cheat("infinite_lives")
    named2 = visemu.cheats.get_named_cheats()
    names2 = [c["name"] for c in named2]
    assert "infinite_lives" not in names2, "disable_cheat no eliminó infinite_lives"
    assert "infinite_ammo" in names2, "disable_cheat eliminó TODOS los trucos en vez de uno solo!"

    # Decodificación y aplicación real de Game Genie
    gg = visemu.cheats.add_game_genie("001-23A-BC4")
    assert gg["valid"] is True, "Game Genie code debe ser válido"
    assert "address" in gg and "value" in gg, "Game Genie debe incluir address y value decodificados"

    # Rechazo estricto de caracteres inválidos (Anti-AI-Slop bugfix)
    gg_invalid_char = visemu.cheats.add_game_genie("00Z-23A-BC4")
    assert gg_invalid_char["valid"] is False, "Carácter no hexadecimal 'Z' debe ser rechazado"
    gg_invalid_char2 = visemu.cheats.add_game_genie("ZZZ-ZZZ-ZZZ")
    assert gg_invalid_char2["valid"] is False, "Código con caracteres 'Z' debe ser rechazado"
    gg_invalid_char3 = visemu.cheats.add_game_genie("001-23A-BC?")
    assert gg_invalid_char3["valid"] is False, "Carácter '?' debe ser rechazado"

    # Rechazo de longitudes inválidas
    assert visemu.cheats.add_game_genie("123-45")["valid"] is False, "Longitud 5 debe ser rechazada"
    assert visemu.cheats.add_game_genie("123-456-78")["valid"] is False, "Longitud 8 debe ser rechazada"

    # Rechazo de direcciones fuera de ROM (>= 0x8000)
    # 422-340 -> addr = 0xF234 >= 0x8000
    assert visemu.cheats.add_game_genie("422-340")["valid"] is False, "Dirección fuera de ROM ($F234) debe ser rechazada"

    # Verificación de intercepción de lectura de ROM (sin escrituras al bus ni alteración de MBC)
    visemu.cheats.clear_cheats()
    rom_addr = 0x1234
    orig_rom_val = visemu.memory.read_byte(rom_addr)

    # 1. Parche incondicional (6 caracteres): '422-34E' -> valor 0x42 en dirección 0x1234
    gg_patch = visemu.cheats.add_game_genie("422-34E")
    assert gg_patch["valid"] is True, "422-34E debe ser válido"
    assert gg_patch["address"] == rom_addr, f"Esperada dirección 0x1234, obtenida 0x{gg_patch['address']:04X}"
    assert gg_patch["value"] == 0x42, f"Esperado valor 0x42, obtenido 0x{gg_patch['value']:02X}"
    assert visemu.memory.read_byte(rom_addr) == 0x42, "Intercepción de lectura de ROM Game Genie falló"

    # Desactivar y verificar que la lectura vuelve al valor original
    visemu.cheats.disable_cheat("422-34E")
    assert visemu.memory.read_byte(rom_addr) == orig_rom_val, "Restauración de valor ROM tras desactivación falló"

    # 2. Parche condicional con compare (9 caracteres)
    # '422-34E-105' -> valor 0x42 en 0x1234 con compare 0xFF
    gg_cmp_match = visemu.cheats.add_game_genie("422-34E-105")
    assert gg_cmp_match["valid"] is True
    assert gg_cmp_match["compare"] == 0xFF
    assert visemu.memory.read_byte(rom_addr) == 0x42, "Game Genie con compare coincidente debe aplicar el parche"

    # '422-34E-000' -> compare 0xBA (no coincide con orig_rom_val 0xFF)
    visemu.cheats.disable_cheat("422-34E-105")
    gg_cmp_mismatch = visemu.cheats.add_game_genie("422-34E-000")
    assert gg_cmp_mismatch["valid"] is True
    assert gg_cmp_mismatch["compare"] != orig_rom_val
    assert visemu.memory.read_byte(rom_addr) == orig_rom_val, "Game Genie con compare no coincidente NO debe aplicar el parche"

    visemu.cheats.clear_cheats()
    assert visemu.memory.read_byte(rom_addr) == orig_rom_val, "clear_cheats debe limpiar todos los parches de ROM"
    visemu.system.log("[TEST] Submódulo cheats verificado (named cheats, Game Genie y desactivación granular).")

    # 11. Submódulo Input
    visemu.input.press_button("A", True)
    visemu.input.press_button("A", False)
    mouse = visemu.input.get_mouse()
    assert "x" in mouse and "y" in mouse and "left" in mouse, "get_mouse debe devolver x, y, left"
    btn_cfg = visemu.input.get_button_config("A")
    assert all(k in btn_cfg for k in ["latch_mode", "auto_fire", "auto_fire_rate_hz", "dwell_time_sec"])
    assert isinstance(visemu.input.is_latched("A"), bool)
    assert isinstance(visemu.input.get_dwell_progress("A"), float)
    visemu.input.set_hover("A", True)
    visemu.input.set_hover("A", False)
    visemu.input.set_orthogonal_dpad(True)
    assert visemu.input.is_orthogonal_dpad() is True
    visemu.input.set_orthogonal_dpad(False)
    assert visemu.input.is_orthogonal_dpad() is False
    visemu.system.log("[TEST] Submódulo input verificado.")

    # 12. Submódulo Drawing
    visemu.drawing.clear_drawings()
    assert visemu.drawing.get_overlay_counts()["total"] == 0
    visemu.drawing.draw_rect(0, 0, 10, 10, 255, 0, 0, 255)
    visemu.drawing.draw_circle(50, 50, 10, 0, 255, 0, 255)
    visemu.drawing.draw_line(0, 0, 100, 100, 0, 0, 255, 255)
    visemu.drawing.draw_text(10, 10, "Test", 255, 255, 255, 255)
    visemu.drawing.draw_health_bar(10, 100, 80, 8, 75.0, 100.0)
    visemu.drawing.draw_vision_box(20.0, 20.0, 40.0, 40.0, "Target", 0.95)
    visemu.drawing.draw_detection_box(20.0, 20.0, 40.0, 40.0, "Target", 255, 255, 0, 255)
    visemu.drawing.draw_rect_filled(5.0, 5.0, 20.0, 20.0, 0xFF00FF00, 3.0)
    visemu.drawing.draw_grid(16.0, 16.0)
    visemu.drawing.draw_crosshair(80.0, 72.0, 5.0)
    counts = visemu.drawing.get_overlay_counts()
    assert counts["total"] > 0 and counts["lines"] > 0 and counts["rects"] > 0
    visemu.drawing.clear_drawings()
    assert visemu.drawing.get_overlay_counts()["total"] == 0
    visemu.system.log("[TEST] Submódulo drawing verificado.")

    # 13. Submódulo UI, Settings y Debug
    visemu.ui.set_status_message("Test Suite OK")
    assert visemu.ui.get_status_message() == "Test Suite OK"
    visemu.ui.set_show_fps(False)
    assert visemu.ui.get_show_fps() is False
    visemu.ui.set_show_fps(True)
    assert visemu.ui.get_show_fps() is True
    visemu.ui.set_vision_overlay_visible(False)
    assert visemu.ui.is_vision_overlay_visible() is False
    visemu.ui.set_vision_overlay_visible(True)
    assert visemu.ui.is_vision_overlay_visible() is True
    visemu.ui.toast("Suite completada", "Pruebas", "", 2.0)

    all_settings = visemu.settings.get_all_settings()
    assert all(k in all_settings for k in ["graphics", "emulation", "audio", "controls", "plugins"])
    visemu.settings.set_plugin_settings(worker_target_fps=60, tts_speech_rate=1.5)
    plg_s = visemu.settings.get_plugin_settings()
    assert plg_s["worker_target_fps"] == 60 and abs(plg_s["tts_speech_rate"] - 1.5) < 0.01
    visemu.settings.set_plugin_settings(worker_target_fps=30, tts_speech_rate=1.0)

    visemu.debug.clear()
    visemu.debug.hit_node(101)
    assert visemu.debug.get_node_pulse(101) > 0.0
    visemu.debug.hit_link(202)
    assert visemu.debug.get_link_pulse(202) > 0.0
    visemu.debug.set_pin_value(303, "0x42")
    assert visemu.debug.get_pin_value(303) == "0x42"
    visemu.debug.set_breakpoint(101, True)
    assert visemu.debug.has_breakpoint(101) is True
    assert 101 in visemu.debug.get_breakpoints()
    visemu.debug.toggle_breakpoint(101)
    assert visemu.debug.has_breakpoint(101) is False
    visemu.debug.set_pin_watched(303, True)
    assert visemu.debug.is_pin_watched(303) is True
    assert 303 in visemu.debug.get_watched_pins()
    visemu.debug.break_at(101, "NodoPrueba")
    pnode = visemu.debug.get_paused_node()
    assert pnode["paused"] is True and pnode["node_id"] == 101 and pnode["name"] == "NodoPrueba"
    visemu.debug.resume()
    visemu.debug.clear()

    # Nuevas utilidades de Memory, CPU y System
    oam_bytes = visemu.memory.get_oam()
    assert len(oam_bytes) == 160, f"get_oam debe devolver 160 bytes, obtenidos {len(oam_bytes)}"
    visemu.memory.write_byte(0xC300, 0x00)
    assert visemu.memory.toggle_bit(0xC300, 2) is True
    assert visemu.memory.read_byte(0xC300) == 0x04
    assert visemu.memory.toggle_bit(0xC300, 2) is False
    assert visemu.memory.read_byte(0xC300) == 0x00

    visemu.memory.fill_memory(0xC310, 8, 0x7E)
    assert visemu.memory.read_bytes(0xC310, 8) == b"\x7E" * 8
    visemu.memory.copy_memory(0xC310, 0xC320, 8)
    assert visemu.memory.read_bytes(0xC320, 8) == b"\x7E" * 8
    visemu.memory.write_bytes(0xC330, b"\xDE\xAD\xBE\xEF")
    pat_hits = visemu.memory.find_pattern(b"\xDE\xAD\xBE\xEF", 0xC300, 0xC350)
    assert 0xC330 in pat_hits

    visemu.cpu.start_profiler()
    assert visemu.cpu.is_profiler_active() is True
    visemu.cpu.stop_profiler()
    assert visemu.cpu.is_profiler_active() is False

    logs_list = visemu.system.get_logs()
    assert isinstance(logs_list, list) and len(logs_list) > 0
    assert isinstance(visemu.system.is_script_running(), bool)
    assert isinstance(visemu.system.get_current_script(), str)

    # Wave 3: PPU, Cheats, Memory, Drawing, CPU, Video, Debug
    visemu.ppu.set_sprite(3, 40, 50, 12, 0x20)
    sp3 = visemu.ppu.get_sprite(3)
    assert sp3["index"] == 3 and sp3["tile"] == 12 and sp3["x_flip"] is True and sp3["visible"] is True
    visemu.ppu.set_tile(0, 5, 6, 0x42)
    assert visemu.ppu.get_tile_at(0, 5, 6) == 0x42
    visemu.ppu.set_lyc(72)
    assert visemu.ppu.get_lyc() == 72
    visemu.ppu.set_palette_registers(bgp=0xE4, obp0=0xD2, obp1=0x1B)
    pal_regs = visemu.ppu.get_palette_registers()
    assert pal_regs["bgp"] == 0xE4 and pal_regs["bgp_shades"] == [0, 1, 2, 3]

    gg6 = visemu.cheats.encode_game_genie(0x1234, 0x42)
    decoded_gg6 = visemu.cheats.add_game_genie(gg6)
    assert decoded_gg6["valid"] is True and decoded_gg6["address"] == 0x1234 and decoded_gg6["value"] == 0x42
    assert visemu.cheats.has_cheat(gg6) is True
    gg9 = visemu.cheats.encode_game_genie(0x0150, 0x00, 0xCD)
    decoded_gg9 = visemu.cheats.add_game_genie(gg9)
    assert decoded_gg9["valid"] is True and decoded_gg9["address"] == 0x0150 and decoded_gg9["value"] == 0x00 and decoded_gg9["compare"] == 0xCD
    gs_code = visemu.cheats.encode_gameshark(0xC123, 0x63, 1)
    assert gs_code == "016323C1"
    gs_applied = visemu.cheats.apply_gameshark(gs_code)
    assert gs_applied["valid"] is True and gs_applied["address"] == 0xC123 and gs_applied["value"] == 0x63
    visemu.cheats.clear_cheats()

    visemu.memory.write_bytes(0xC340, b"123456789")
    crc = visemu.memory.compute_crc32(0xC340, 0xC348)
    assert crc == 0xCBF43926, f"CRC32 IEEE 802.3 de '123456789' debe ser 0xCBF43926, obtenido {hex(crc)}"
    visemu.memory.xor_memory(0xC340, 9, 0x5A)
    assert visemu.memory.compute_crc32(0xC340, 0xC348) != 0xCBF43926
    visemu.memory.xor_memory(0xC340, 9, 0x5A)
    assert visemu.memory.compute_crc32(0xC340, 0xC348) == 0xCBF43926
    visemu.memory.write_bcd(0xC350, 987654, 3, True)
    assert visemu.memory.read_bcd(0xC350, 3, True) == 987654
    visemu.memory.write_bcd(0xC354, 4219, 2, False)
    assert visemu.memory.read_bcd(0xC354, 2, False) == 4219

    visemu.drawing.clear_drawings()
    visemu.drawing.draw_polygon([(10.0, 10.0), (30.0, 10.0), (20.0, 25.0)], closed=True)
    visemu.drawing.draw_arrow(10.0, 10.0, 50.0, 40.0)
    visemu.drawing.draw_progress_ring(80.0, 72.0, 12.0, 0.5, segments=8)
    assert visemu.drawing.get_overlay_counts()["lines"] >= 10
    visemu.drawing.clear_drawings()

    visemu.cpu.add_breakpoint(0x0250)
    assert visemu.cpu.has_breakpoint(0x0250) is True
    visemu.cpu.remove_breakpoint(0x0250)
    assert visemu.cpu.has_breakpoint(0x0250) is False
    orig_sp = visemu.cpu.get_cpu_register("SP")
    visemu.cpu.set_sp(0xDFEC)
    visemu.cpu.push_stack(0xBEEF)
    stack_words = visemu.cpu.read_stack(1)
    assert len(stack_words) == 1 and stack_words[0] == 0xBEEF
    popped = visemu.cpu.pop_stack()
    assert popped == 0xBEEF and visemu.cpu.get_cpu_register("SP") == 0xDFEC
    visemu.cpu.set_sp(orig_sp)

    lum = visemu.video.get_frame_luminance()
    assert 0.0 <= lum <= 255.0
    visemu.video.set_camera_zoom(2.0)
    visemu.video.set_camera_offset(12.0, -8.0)
    visemu.video.reset_camera()
    cam_after_reset = visemu.video.get_camera()
    assert abs(cam_after_reset["zoom"] - 1.0) < 0.001 and cam_after_reset["offset_x"] == 0.0

    visemu.debug.hit_node(77)
    assert visemu.debug.is_node_active(77) is True
    visemu.debug.hit_link(88)
    assert visemu.debug.is_link_active(88) is True
    visemu.debug.toggle_pin_watched(99)
    assert visemu.debug.is_pin_watched(99) is True
    visemu.debug.toggle_pin_watched(99)
    assert visemu.debug.is_pin_watched(99) is False
    visemu.debug.update_timers(10.0)
    assert visemu.debug.is_node_active(77) is False
    visemu.debug.clear()

    visemu.system.log("[TEST] Submódulos ui, settings, debug y extensiones Wave 3 verificados.")

    # 14. Eliminación de fallbacks silenciosos (Validación estricta de excepciones)
    def assert_raises(fn, exc_types, msg=""):
        try:
            fn()
            assert False, f"Se esperaba excepcion ({exc_types}) pero la llamada tuvo exito: {msg}"
        except exc_types:
            pass
        except Exception as e:
            assert False, f"Se esperaba ({exc_types}) pero se lanzo {type(e).__name__}: {e} en: {msg}"

    # Input: boton invalido y tasas invalidas
    assert_raises(lambda: visemu.input.press_button("INVALID_BTN", True), ValueError, "press_button boton invalido")
    assert_raises(lambda: visemu.input.is_button_pressed("FOO_BAR"), ValueError, "is_button_pressed boton invalido")
    assert_raises(lambda: visemu.input.set_autofire("A", True, -1.0), ValueError, "set_autofire tasa negativa")
    assert_raises(lambda: visemu.input.set_dwell("A", -0.5), ValueError, "set_dwell duracion negativa")

    # CPU: registro desconocido, valor fuera de rango [0, 0xFF], flag o interrupcion invalida
    assert_raises(lambda: visemu.cpu.get_cpu_register("NOT_A_REG"), ValueError, "get_cpu_register desconocido")
    assert_raises(lambda: visemu.cpu.set_cpu_register("NOT_A_REG", 10), ValueError, "set_cpu_register desconocido")
    assert_raises(lambda: visemu.cpu.set_cpu_register("A", 300), (ValueError, IndexError), "set_cpu_register valor > 0xFF")
    assert_raises(lambda: visemu.cpu.set_cpu_flag("INVALID_FLAG", True), ValueError, "set_cpu_flag invalido")
    assert_raises(lambda: visemu.cpu.trigger_interrupt("UNKNOWN_INT"), ValueError, "trigger_interrupt invalido")
    assert_raises(lambda: visemu.cpu.disassemble_range(0x0100, -1), ValueError, "disassemble_range count negativo")

    # Video: coordenadas fuera de pantalla, preset de paleta, shader o modo de escala desconocido
    assert_raises(lambda: visemu.video.get_pixel(160, 50), IndexError, "get_pixel x fuera de rango")
    assert_raises(lambda: visemu.video.get_pixel(50, 144), IndexError, "get_pixel y fuera de rango")
    assert_raises(lambda: visemu.video.set_pixel(200, 50, 0, 0, 0, 255), IndexError, "set_pixel x fuera de rango")
    assert_raises(lambda: visemu.video.set_palette("UNKNOWN_THEME"), ValueError, "set_palette desconocido")
    assert_raises(lambda: visemu.video.apply_fx("UNKNOWN_FX"), ValueError, "apply_fx desconocido")
    assert_raises(lambda: visemu.video.set_scaling_mode("UNKNOWN_SCALING"), ValueError, "set_scaling_mode desconocido")

    # Audio: canal fuera de [1, 4], efecto de sonido desconocido
    assert_raises(lambda: visemu.audio.set_channel_mute(0, True), IndexError, "canal audio 0 fuera de rango")
    assert_raises(lambda: visemu.audio.set_channel_mute(5, True), IndexError, "canal audio 5 fuera de rango")
    assert_raises(lambda: visemu.audio.is_channel_muted(9), IndexError, "is_channel_muted canal 9")
    assert_raises(lambda: visemu.audio.play_sound_effect("UNKNOWN_SFX"), ValueError, "play_sound_effect desconocido")

    # PPU: tile_id >= 384, longitud de tile != 16, mapa invalido, capa invalida
    assert_raises(lambda: visemu.ppu.get_tile(384), IndexError, "get_tile tile_id 384")
    assert_raises(lambda: visemu.ppu.get_tile_data(500), IndexError, "get_tile_data 500")
    assert_raises(lambda: visemu.ppu.set_tile_data(0, b"too_short"), ValueError, "set_tile_data tamano != 16")
    assert_raises(lambda: visemu.ppu.get_background_map(2), IndexError, "map_index 2 fuera de rango")
    assert_raises(lambda: visemu.ppu.set_layer_visible("UNKNOWN_LAYER", True), ValueError, "set_layer_visible invalido")
    assert_raises(lambda: visemu.ppu.is_layer_visible("UNKNOWN_LAYER"), ValueError, "is_layer_visible invalido")

    # Cartridge & System: bancos fuera de rango, slots fuera de [0, 9], velocidad no positiva
    assert_raises(lambda: visemu.cartridge.set_rom_bank(100), IndexError, "set_rom_bank fuera de rango")
    assert_raises(lambda: visemu.cartridge.set_ram_bank(10), IndexError, "set_ram_bank fuera de rango")
    assert_raises(lambda: visemu.cartridge.set_rtc(61, 0, 0, 0), IndexError, "set_rtc segundos > 59")
    assert_raises(lambda: visemu.system.save_state(15), IndexError, "save_state slot 15")
    assert_raises(lambda: visemu.system.load_state(-1), IndexError, "load_state slot -1")
    assert_raises(lambda: visemu.system.set_speed(-2.0), ValueError, "set_speed negativo")
    assert_raises(lambda: visemu.system.rewind(0), ValueError, "rewind pasos <= 0")

    # Cheats & UI: congelar ROM (< 0x8000), region de busqueda invalida, operador diff desconocido, tema UI invalido
    assert_raises(lambda: visemu.cheats.freeze_memory(0x0150, 0x00), ValueError, "freeze_memory en ROM")
    assert_raises(lambda: visemu.cheats.add_freeze_cheat("bad_rom", 0x1000, 0x55), ValueError, "add_freeze_cheat en ROM")
    assert_raises(lambda: visemu.cheats.search_memory(42, "unknown_region"), ValueError, "search_memory region invalida")
    assert_raises(lambda: visemu.cheats.memory_diff("unknown_op", 0, 0), ValueError, "memory_diff operador invalido")
    assert_raises(lambda: visemu.ui.set_theme("UNKNOWN_THEME"), ValueError, "set_theme invalido")
    assert_raises(lambda: visemu.timer.set_clock_frequency(12345), ValueError, "set_clock_frequency invalida")
    assert_raises(lambda: visemu.drawing.draw_grid(0.0, 8.0), ValueError, "draw_grid cell_w 0")
    assert_raises(lambda: visemu.drawing.draw_crosshair(10.0, 10.0, -1.0), ValueError, "draw_crosshair size negativo")
    end_byte = visemu.memory.read_byte(0xFFFF)
    assert_raises(lambda: visemu.memory.read_bytes(0xFFFF, 2), IndexError)
    assert_raises(lambda: visemu.memory.write_bytes(0xFFFF, b"ab"), IndexError)
    assert_raises(lambda: visemu.memory.read_word(0xFFFF), IndexError)
    assert_raises(lambda: visemu.memory.read_int32(0xFFFD), IndexError)
    assert_raises(lambda: visemu.memory.write_string(0xFFFF, "x"), IndexError)
    assert visemu.memory.read_byte(0xFFFF) == end_byte
    assert_raises(lambda: visemu.system.on_scanline(154, lambda line: None), IndexError)
    assert_raises(lambda: visemu.cartridge.read_rom_word((1 << 64) - 1), IndexError)
    assert_raises(lambda: visemu.memory.toggle_bit(0xC000, 8), IndexError, "toggle_bit > 7")
    assert_raises(lambda: visemu.memory.fill_memory(0xFFF0, 32, 0), IndexError, "fill_memory fuera de 64KB")
    assert_raises(lambda: visemu.memory.find_pattern(b""), ValueError, "find_pattern patron vacio")
    assert_raises(lambda: visemu.settings.set_plugin_settings(worker_target_fps=0), ValueError, "worker_target_fps 0")
    assert_raises(lambda: visemu.ppu.get_sprite(40), IndexError, "get_sprite fuera de rango")
    assert_raises(lambda: visemu.ppu.get_tile_at(0, 32, 0), IndexError, "get_tile_at x=32")
    assert_raises(lambda: visemu.cheats.encode_game_genie(0xC000, 0x01), ValueError, "encode_game_genie en RAM")
    assert_raises(lambda: visemu.cheats.encode_gameshark(0x0150, 0x01), ValueError, "encode_gameshark en ROM")
    assert_raises(lambda: visemu.memory.read_bcd(0xC000, 5), ValueError, "read_bcd > 4 bytes")
    assert_raises(lambda: visemu.drawing.draw_polygon([(1.0, 2.0)]), ValueError, "draw_polygon 1 punto")
    assert_raises(lambda: visemu.drawing.draw_progress_ring(10.0, 10.0, -5.0, 0.5), ValueError, "draw_progress_ring radio negativo")
    assert_raises(lambda: visemu.cpu.read_stack(0), ValueError, "read_stack 0")
    assert_raises(lambda: visemu.debug.update_timers(-1.0), ValueError, "update_timers negativo")

    # =========================================================================
    # 18. Wave 4: System, Cartridge, Input, Timer, Settings & UI
    # =========================================================================
    # System: serial registers, emulation settings, clear_all_callbacks
    visemu.system.set_serial_registers(0x41, 0x81)
    ser = visemu.system.get_serial_registers()
    assert_eq(ser["SB"], 0x41, "serial SB")
    assert_eq(ser["internal_clock"], True, "serial internal_clock")
    emu_cfg = visemu.system.get_emulation_settings()
    assert_true("speed_multiplier" in emu_cfg, "get_emulation_settings keys")
    visemu.system.set_emulation_settings(speed_multiplier=1.5, pause_on_focus_loss=True)
    assert_true(abs(visemu.system.get_emulation_settings()["speed_multiplier"] - 1.5) < 0.01, "set_emulation_settings speed")
    assert_eq(visemu.system.get_emulation_settings()["pause_on_focus_loss"], True, "set_emulation_settings focus")
    visemu.system.set_emulation_settings(speed_multiplier=1.0, pause_on_focus_loss=False)
    visemu.system.clear_all_callbacks()

    # Cartridge: clear_sram, read_rom_byte, read_rom_word, search_rom, resolve_rom_offset
    if visemu.cartridge.get_ram_bank_count() > 0:
        assert_eq(visemu.cartridge.clear_sram(0xAA), True, "clear_sram(0xAA)")
        sram_sample = visemu.cartridge.get_sram()
        assert_true(len(sram_sample) > 0 and sram_sample[0] == 0xAA, "clear_sram content")
        visemu.cartridge.clear_sram(0xFF)
    if visemu.cartridge.has_cartridge():
        rom_b0 = visemu.cartridge.read_rom_byte(0x0100)
        rom_w0 = visemu.cartridge.read_rom_word(0x0100)
        assert_eq(rom_w0 & 0xFF, rom_b0, "read_rom_word low byte matches read_rom_byte")
        pat = bytes([visemu.cartridge.read_rom_byte(0x0104), visemu.cartridge.read_rom_byte(0x0105)])
        rom_hits = visemu.cartridge.search_rom(pat)
        assert_true(0x0104 in rom_hits, "search_rom finds clásica header bytes")
    else:
        assert_eq(visemu.cartridge.search_rom(b"\x00"), [], "search_rom sin ROM cargada")
    resolved_b0 = visemu.cartridge.resolve_rom_offset(0x0150)
    assert_eq(resolved_b0["bank"], 0, "resolve_rom_offset bank 0")
    assert_eq(resolved_b0["address"], 0x0150, "resolve_rom_offset addr 0")
    resolved_b2 = visemu.cartridge.resolve_rom_offset(0x8123)
    assert_eq(resolved_b2["bank"], 2, "resolve_rom_offset bank 2")
    assert_eq(resolved_b2["address"], 0x4123, "resolve_rom_offset addr bank 2")

    # Input: get_joypad_mask, get_joypad_register, tap_button, reset_pipeline, controls_settings
    visemu.input.reset_pipeline()
    assert_eq(visemu.input.get_joypad_mask(), 0, "get_joypad_mask tras reset_pipeline")
    p1_reg = visemu.input.get_joypad_register()
    assert_true("raw" in p1_reg and "low_nibble" in p1_reg, "get_joypad_register keys")
    visemu.input.tap_button("A", 2, 1)
    ctrl_cfg = visemu.input.get_controls_settings()
    assert_true("default_dwell_time" in ctrl_cfg, "get_controls_settings keys")
    visemu.input.set_controls_settings(default_dwell_time=0.5, default_autofire_rate=12.0, orthogonal_dpad_lock=True)
    assert_eq(visemu.input.is_orthogonal_dpad(), True, "set_controls_settings orthogonal_dpad_lock")
    visemu.input.set_controls_settings(default_dwell_time=0.8, default_autofire_rate=8.0, orthogonal_dpad_lock=False)

    # Timer: get_cycles_per_tick, get_ticks_to_overflow, get_cycles_to_overflow, get_overflow_period_ms
    visemu.timer.set_clock_frequency(4096)
    visemu.timer.set_timer_counter(200)
    visemu.timer.set_timer_modulo(128)
    assert_eq(visemu.timer.get_cycles_per_tick(), 1024, "get_cycles_per_tick @ 4096Hz")
    assert_eq(visemu.timer.get_ticks_to_overflow(), 56, "get_ticks_to_overflow @ TIMA=200")
    assert_eq(visemu.timer.get_cycles_to_overflow(), 56 * 1024, "get_cycles_to_overflow")
    assert_true(visemu.timer.get_overflow_period_ms() > 30.0, "get_overflow_period_ms > 30ms")

    # Settings: get/set_graphics_settings, get/set_audio_settings
    gfx_s = visemu.settings.get_graphics_settings()
    assert_true("lcd_ghosting_factor" in gfx_s, "get_graphics_settings keys")
    visemu.settings.set_graphics_settings(palette_theme=2, lcd_ghosting_factor=0.4, crt_scanlines=True)
    assert_eq(visemu.settings.get_graphics_settings()["palette_theme"], 2, "set_graphics_settings palette_theme")
    assert_eq(visemu.settings.get_graphics_settings()["crt_scanlines"], True, "set_graphics_settings crt_scanlines")
    aud_s = visemu.settings.get_audio_settings()
    assert_true("master_volume" in aud_s, "get_audio_settings keys")
    visemu.settings.set_audio_settings(master_volume=0.75, ducking_active=True)
    assert_true(abs(visemu.settings.get_audio_settings()["master_volume"] - 0.75) < 0.01, "set_audio_settings master_volume")
    assert_eq(visemu.settings.get_audio_settings()["ducking_active"], True, "set_audio_settings ducking_active")
    visemu.settings.reset_settings()

    # UI: clear_status_message, toast_success, toast_warning, toast_error
    visemu.ui.set_status_message("Estado temporal")
    visemu.ui.clear_status_message()
    assert_eq(visemu.ui.get_status_message(), "", "clear_status_message")
    visemu.ui.toast_success("Prueba OK")
    visemu.ui.toast_warning("Prueba Aviso")
    visemu.ui.toast_error("Prueba Error")

    # Validaciones de excepcion Wave 4
    assert_raises(lambda: visemu.system.set_emulation_settings(speed_multiplier=-1.0), ValueError, "speed_multiplier negativo")
    assert_raises(lambda: visemu.cartridge.read_rom_byte(0xFFFFFFF), IndexError, "read_rom_byte fuera de rango")
    assert_raises(lambda: visemu.cartridge.search_rom(b""), ValueError, "search_rom patron vacio")
    assert_raises(lambda: visemu.input.tap_button("A", 0, 1), ValueError, "tap_button hold_frames=0")
    assert_raises(lambda: visemu.settings.set_graphics_settings(scaling_mode=99), ValueError, "scaling_mode invalido")
    assert_raises(lambda: visemu.settings.set_audio_settings(master_volume=2.0), ValueError, "master_volume > 1.0")

    visemu.system.log("[TEST] Manejo estricto de excepciones y eliminacion de fallbacks silenciosos verificado.")

    visemu.system.log("=== TODOS LOS TESTS DE VISEMU RUNTIME PASARON AL 100% ===")


class TestVisEmuRuntime(unittest.TestCase):
    @unittest.skipUnless(HAS_VISEMU, "visemu module is embedded in emulator runtime")
    def test_full_runtime_suite(self):
        run_tests()


if __name__ == "__main__":
    if HAS_VISEMU:
        run_tests()
    else:
        unittest.main()
