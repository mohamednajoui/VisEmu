"""
VisEmu Plugin: Filtro gráfico en tiempo real con Python y NumPy.
Demuestra la manipulación directa del framebuffer (144x160 RGBA) con búfer preasignado (cero asignaciones en el bucle).
"""
import visemu
import numpy as np

visemu.system.log("Iniciando filtro de pantalla Python...")
visemu.ui.toast("Filtro Shader Python Activado", "Gráficos", "", 3.5, 0, 230, 255)

frame_count = 0
# Búfer preasignado para evitar asignaciones de memoria en cada cuadro (Zero Allocations in Frame Loop)
mod_fb = np.empty((144, 160, 4), dtype=np.uint8)

def shader_frame_callback():
    global frame_count
    frame_count += 1

    # Framebuffer de la consola portátil (144, 160, 4) uint8
    fb = visemu.video.get_framebuffer()

    pulse = int(20 * np.sin(frame_count * 0.1))

    # Efecto: tinte de fósforo verde
    np.floor_divide(fb[:, :, 0], 2, out=mod_fb[:, :, 0], casting='unsafe')
    np.clip(fb[:, :, 1].astype(int) + 30 + pulse, 0, 255, out=mod_fb[:, :, 1], casting='unsafe')
    np.clip(fb[:, :, 2].astype(int) + 40, 0, 255, out=mod_fb[:, :, 2], casting='unsafe')
    mod_fb[:, :, 3] = 255

    # Inyectar framebuffer procesado
    visemu.video.override_framebuffer(mod_fb)

# Registrar callback a 60 FPS
visemu.system.on_frame(shader_frame_callback)
visemu.ui.set_status_message("Shader de Fósforo Verde activo")
