"""
Filtre de pantalla fet amb Python i NumPy sobre el framebuffer de 144x160 RGBA.
"""
import visemu
import numpy as np

visemu.system.log("Iniciando filtro de pantalla Python...")
visemu.ui.toast("Filtro Shader Python Activado", "Gráficos", "", 3.5, 0, 230, 255)

frame_count = 0
# buffer reutilitzable per no reservar memòria nova a cada frame
mod_fb = np.empty((144, 160, 4), dtype=np.uint8)

def shader_frame_callback():
    global frame_count
    frame_count += 1

    # framebuffer de la Game Boy (144, 160, 4) uint8
    fb = visemu.video.get_framebuffer()

    pulse = int(20 * np.sin(frame_count * 0.1))

    # efecte de tint verd
    np.floor_divide(fb[:, :, 0], 2, out=mod_fb[:, :, 0], casting='unsafe')
    np.clip(fb[:, :, 1].astype(int) + 30 + pulse, 0, 255, out=mod_fb[:, :, 1], casting='unsafe')
    np.clip(fb[:, :, 2].astype(int) + 40, 0, 255, out=mod_fb[:, :, 2], casting='unsafe')
    mod_fb[:, :, 3] = 255

    # passem la imatge modificada a la pantalla
    visemu.video.override_framebuffer(mod_fb)

# callback a cada frame (60 FPS)
visemu.system.on_frame(shader_frame_callback)
visemu.ui.set_status_message("Shader de Fósforo Verde activo")
