"""
VisEmu Plugin: Superposición HUD vectorial sobre el juego.
Demuestra el dibujado de primitivas (cajas delimitadoras, texto, retícula) sobre el viewport.
"""
import visemu

visemu.system.log("Proyectando superposición HUD...")

# Limpiar dibujos anteriores
visemu.drawing.clear_drawings()

# 1. Caja de Diálogo / Subtítulos en la parte inferior
visemu.drawing.draw_detection_box(8.0, 96.0, 144.0, 40.0, "Cuadro de Diálogo", 0, 230, 255, 230)

# 2. Caja de Hitbox sobre el Personaje Principal
visemu.drawing.draw_detection_box(68.0, 56.0, 24.0, 32.0, "Jugador (Hitbox)", 0, 255, 128, 240)

# 3. Retícula en el centro
visemu.drawing.draw_detection_box(76.0, 68.0, 8.0, 8.0, "Target", 255, 60, 60, 255)

# 4. Telemetría de Depuración en CPU
regs = visemu.cpu.get_cpu_registers()
visemu.ui.set_status_message(f"HUD Activo | PC=${regs['PC']:04X} SP=${regs['SP']:04X}")
visemu.system.log("Superposición HUD proyectada.")
