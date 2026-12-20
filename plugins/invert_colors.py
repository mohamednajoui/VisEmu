"""
Exemple d'inversió de colors canviant la paleta o directament amb NumPy.
"""
import visemu

visemu.system.log("=== INVIRTIENDO COLORES DE LA PANTALLA ===")

# opció 1: invertir canviant la paleta de la DMG
# li donem la volta als 4 tons (0: més fosc, 3: més clar)
visemu.video.set_custom_palette(
    0xFF081820,  # color 0 (abans clar, ara fosc)
    0xFF346856,  # color 1 (gris fosc)
    0xFF88C070,  # color 2 (gris clar)
    0xFFE0F8D0   # color 3 (abans fosc, ara clar)
)

# opció 2: invertir directament la matriu NumPy del framebuffer
fb = visemu.video.get_framebuffer()
fb[:, :, :3] = 255 - fb[:, :, :3]

visemu.ui.set_status_message("Modo Alto Contraste: Colores Invertidos")
visemu.system.log("Colores invertidos correctamente en la paleta y en el framebuffer!")
