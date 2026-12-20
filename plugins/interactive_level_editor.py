"""
Editor senzill de tiles amb el ratolí sobre la pantalla del joc.
Agafa les coordenades del ratolí, marca el tile i deixa editar el mapa de fons (0x9800).
"""
import visemu

selected_tile = 1

def on_frame():
    global selected_tile

    m = visemu.input.get_mouse()
    visemu.drawing.clear_drawings()

    if m.get("hover", False):
        gx = m["x"]
        gy = m["y"]
        tile_x = gx // 8
        tile_y = gy // 8

        # marca el tile de 8x8 on hi ha el ratolí
        bx = float(tile_x * 8)
        by = float(tile_y * 8)
        visemu.drawing.draw_rect(bx, by, 8.0, 8.0, 0, 255, 200, 160, filled=False, thickness=1.5)
        visemu.drawing.draw_circle(float(gx), float(gy), 3.0, 255, 230, 0, 220, filled=True)

        # coordenades en pantalla
        visemu.drawing.draw_rect(2.0, 130.0, 75.0, 12.0, 0, 0, 0, 180, filled=True)
        visemu.drawing.draw_text(4.0, 131.0, f"X:{gx} Y:{gy} T:[{tile_x},{tile_y}]", 0, 255, 255, 255)

        # amb clic esquerre posem el tile a la VRAM / mapa de fons
        if m.get("left", False):
            visemu.ppu.set_tile(0, tile_x, tile_y, selected_tile)

def run():
    visemu.system.log("=== INICIANDO EDITOR DE MOSAICOS INTERACTIVO ===")
    visemu.system.on_frame(on_frame)
    visemu.ui.toast("Editor de Mosaicos Activo", title="VisEmu", icon="", duration=3.0)
    visemu.ui.set_status_message("Editor de Mosaicos: Clic en pantalla para colocar baldosas")

if __name__ == "__main__":
    run()
