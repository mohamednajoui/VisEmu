"""
Exemple de dibuix d'un HUD senzill (caixes, text i creu al centre) sobre la pantalla del joc.
"""
import visemu

visemu.system.log("Proyectando superposición HUD...")

# neteja el dibuix anterior
visemu.drawing.clear_drawings()

# caixa de subtítols a baix
visemu.drawing.draw_detection_box(8.0, 96.0, 144.0, 40.0, "Cuadro de Diálogo", 0, 230, 255, 230)

# caixa de hitbox a sobre del personatge
visemu.drawing.draw_detection_box(68.0, 56.0, 24.0, 32.0, "Jugador (Hitbox)", 0, 255, 128, 240)

# creu al centre
visemu.drawing.draw_detection_box(76.0, 68.0, 8.0, 8.0, "Target", 255, 60, 60, 255)

# dades de la CPU a la cantonada
regs = visemu.cpu.get_cpu_registers()
visemu.ui.set_status_message(f"HUD Activo | PC=${regs['PC']:04X} SP=${regs['SP']:04X}")
visemu.system.log("Superposición HUD proyectada.")
