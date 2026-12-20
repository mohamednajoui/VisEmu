"""
Script para VisEmu: Inversión de colores de la pantalla.
Demuestra tanto la manipulación de paletas como la inversión directa con NumPy en el framebuffer.
"""
import visemu

visemu.system.log("=== INVIRTIENDO COLORES DE LA PANTALLA ===")

# Metodo 1: Inversion instantanea mediante paleta de hardware DMG
# Invierte el orden de los 4 tonos (0: mas oscuro, 3: mas claro)
visemu.video.set_custom_palette(
    0xFF081820,  # Color 0 (antes blanco verdoso, ahora negro verdoso)
    0xFF346856,  # Color 1 (gris oscuro)
    0xFF88C070,  # Color 2 (gris claro)
    0xFFE0F8D0   # Color 3 (antes negro verdoso, ahora blanco verdoso)
)

# Metodo 2: Inversion directa por matriz NumPy sobre el framebuffer en memoria
fb = visemu.video.get_framebuffer()
fb[:, :, :3] = 255 - fb[:, :, :3]

visemu.ui.set_status_message("Modo Alto Contraste: Colores Invertidos")
visemu.system.log("Colores invertidos correctamente en la paleta y en el framebuffer!")
