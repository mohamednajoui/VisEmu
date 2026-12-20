"""
VisEmu Plugin: Verificación de inspección de hardware y subsistemas del motor.
Comprueba lectura y modificación de registros de CPU, PPU, APU, temporizadores,
acceso a memoria de 16 bits y escáner de trucos.
"""
import visemu

def log(msg):
    visemu.system.log(msg)

log("[AdvancedInspect] Iniciando inspección de subsistemas del emulador...")

# 1. Inspeccion y manipulacion de CPU
cpu = visemu.cpu.get_cpu_state()
log(f"[AdvancedInspect] CPU: PC=${cpu['PC']:04X}, SP=${cpu['SP']:04X}, A=${cpu['A']:02X}")
log(f"[AdvancedInspect] Banderas: Z={cpu['flag_z']}, N={cpu['flag_n']}, H={cpu['flag_h']}, C={cpu['flag_c']}")
log(f"[AdvancedInspect] Ciclos totales ejecutados: {cpu['total_cycles']}")

# Modificar un registro de CPU
visemu.cpu.set_cpu_registers(a=0x42, b=0x10)
cpu_after = visemu.cpu.get_cpu_state()
log(f"[AdvancedInspect] Modificacion CPU verificada: A=${cpu_after['A']:02X}, B=${cpu_after['B']:02X}")

# 2. Desensamblado de rango de instrucciones
dis = visemu.cpu.disassemble_range(0x0100, 3)
log(f"[AdvancedInspect] Desensamblado $0100..$0103: {dis}")

# 3. Acceso a memoria de 16-bit y High RAM (HRAM)
visemu.memory.write_word(0xC020, 0x1234)
val16 = visemu.memory.read_word(0xC020)
log(f"[AdvancedInspect] Palabra 16-bit escrita en $C020: 0x{val16:04X} (esperado 0x1234)")
assert val16 == 0x1234, "Fallo al validar lectura/escritura de 16 bits"

hram = visemu.memory.get_hram()
log(f"[AdvancedInspect] HRAM obtenida: {len(hram)} bytes")

# 4. Registros PPU y Scroll
ppu = visemu.ppu.get_ppu_registers()
log(f"[AdvancedInspect] PPU: LCDC=0x{ppu['LCDC']:02X}, STAT=0x{ppu['STAT']:02X}, LY={ppu['LY']}, Modo={ppu['ppu_mode']}")
log(f"[AdvancedInspect] PPU Flags: LCD_ON={ppu['lcd_enabled']}, Sprites={ppu['sprites_enabled']}, BG={ppu['bg_enabled']}")

scroll = visemu.ppu.get_scroll()
log(f"[AdvancedInspect] Scroll actual: SCX={scroll['scx']}, SCY={scroll['scy']}, WX={scroll['wx']}, WY={scroll['wy']}")

# Modificar scroll
visemu.ppu.set_scroll(scx=10, scy=20)
scroll2 = visemu.ppu.get_scroll()
log(f"[AdvancedInspect] Scroll modificado: SCX={scroll2['scx']}, SCY={scroll2['scy']}")

# 5. Tilemap de ventana
win_map = visemu.ppu.get_window_map()
log(f"[AdvancedInspect] Matriz NumPy Window Map recibida: forma={win_map.shape}, tipo={win_map.dtype}")

# 6. Temporizador de hardware (DIV, TIMA, TMA, TAC)
timer = visemu.timer.get_timer_state()
log(f"[AdvancedInspect] Timer: DIV={timer['DIV']}, TIMA={timer['TIMA']}, TMA={timer['TMA']}, TAC={timer['TAC']}")
log(f"[AdvancedInspect] Timer Activo={timer['timer_enabled']}, Frecuencia={timer['clock_freq_hz']} Hz")

# Modificar temporizador
visemu.timer.set_timer_state(tima=0x50, tac=0x05)
timer2 = visemu.timer.get_timer_state()
log(f"[AdvancedInspect] Timer actualizado: TIMA={timer2['TIMA']}, TAC={timer2['TAC']}")

# 7. Registros de audio APU
apu = visemu.audio.get_apu_state()
log(f"[AdvancedInspect] APU: NR50=0x{apu['NR50_master_vol']:02X}, NR51=0x{apu['NR51_panning']:02X}, NR52=0x{apu['NR52_sound_on']:02X}")
log(f"[AdvancedInspect] APU Sonido Activo: {apu['sound_enabled']}, Ch1={apu['ch1_active']}, Ch2={apu['ch2_active']}")

# 8. Parametros y Ajustes del Motor en tiempo real
spd = visemu.system.get_speed()
log(f"[AdvancedInspect] Velocidad inicial: {spd:.2f}x")
visemu.system.set_speed(1.5)
log(f"[AdvancedInspect] Nueva velocidad: {visemu.system.get_speed():.2f}x")
visemu.system.set_speed(1.0) # Restaurar

vol = visemu.audio.get_master_volume()
log(f"[AdvancedInspect] Volumen inicial: {vol:.2f}")
visemu.audio.set_master_volume(0.9)

# Efectos graficos
visemu.video.set_lcd_ghosting(True, 0.35)
visemu.video.set_lcd_grid(True, 0.15)
visemu.video.set_scaling_mode("2x")
log(f"[AdvancedInspect] Modo de escalado: {visemu.video.get_scaling_mode()}")
visemu.video.set_scaling_mode("aspect")

# 9. Primitivas de Dibujo OSD (HUD con rectangulos, textos, circulos y lineas)
visemu.drawing.clear_drawings()
visemu.drawing.draw_rect(10, 10, 140, 30, 0, 255, 128, 200, filled=False, thickness=2.0)
visemu.drawing.draw_text(16, 16, "VISEMU 2.0 ADVANCED API", 0, 255, 200, 255, scale=1.0)
visemu.drawing.draw_circle(80, 72, 20, 255, 50, 50, 180, filled=False, thickness=1.5)
visemu.drawing.draw_line(0, 0, 160, 144, 255, 255, 0, 150, thickness=1.0)
log("[AdvancedInspect] Primitivas HUD dibujadas en pantalla!")

# 10. Escaneo de memoria (Cheat Engine)
visemu.memory.write_byte(0xC100, 99)
visemu.memory.write_byte(0xC200, 99)
visemu.memory.write_byte(0xC350, 99)
matches = visemu.cheats.search_memory(99, "wram")
log(f"[AdvancedInspect] Busqueda de memoria para valor 99 en WRAM: {len(matches)} coincidencias encontradas")
assert 0xC100 in matches and 0xC200 in matches and 0xC350 in matches, "Fallo en search_memory"

# 11. Cabecera de ROM
header = visemu.cartridge.get_cartridge_header()
log(f"[AdvancedInspect] Cabecera ROM: {header}")

log("[AdvancedInspect] Verificación de subsistemas completada con éxito.")
