"""
VisEmu Plugin: Ciclo de Paletas Arcoiris Dinamico.
Cambia suavemente la tonalidad de la pantalla de juego en cada fotograma.
"""
import visemu

visemu.system.log("=== INICIANDO CICLO ARCOIRIS DINAMICO ===")
frame_counter = 0

def hsv_to_rgb(h, s, v):
    i = int(h * 6)
    f = (h * 6) - i
    p = v * (1 - s)
    q = v * (1 - s * f)
    t = v * (1 - s * (1 - f))
    i %= 6
    if i == 0: r, g, b = v, t, p
    elif i == 1: r, g, b = q, v, p
    elif i == 2: r, g, b = p, v, t
    elif i == 3: r, g, b = p, q, v
    elif i == 4: r, g, b = t, p, v
    else: r, g, b = v, p, q
    return int(r * 255), int(g * 255), int(b * 255)

def to_argb(r, g, b):
    return (0xFF << 24) | (r << 16) | (g << 8) | b

def bucle_arcoiris():
    global frame_counter
    frame_counter += 1
    
    # Cada 2 cuadros actualizar tono
    hue = (frame_counter * 0.005) % 1.0
    
    # Generar 4 tonos coordinados
    r0, g0, b0 = hsv_to_rgb(hue, 0.25, 0.98) # Fondo muy claro
    r1, g1, b1 = hsv_to_rgb(hue, 0.50, 0.75) # Tono medio claro
    r2, g2, b2 = hsv_to_rgb(hue, 0.75, 0.45) # Tono medio oscuro
    r3, g3, b3 = hsv_to_rgb(hue, 0.95, 0.15) # Tono muy oscuro / sombras
    
    c0 = to_argb(r0, g0, b0)
    c1 = to_argb(r1, g1, b1)
    c2 = to_argb(r2, g2, b2)
    c3 = to_argb(r3, g3, b3)
    
    visemu.video.set_custom_palette(c0, c1, c2, c3)
    
    if frame_counter % 180 == 0:
        visemu.ui.set_status_message(f"Arcoiris activo (Hue: {hue:.2f})")

visemu.system.on_frame(bucle_arcoiris)
visemu.ui.set_status_message("Efecto Arcoiris Dinamico Activado")
visemu.system.log("Ciclo de colores ejecutandose a 60 FPS!")
