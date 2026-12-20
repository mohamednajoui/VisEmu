"""
VisEmu Plugin: Efectos de raster, degradados de paleta por scanline y modulación de audio.
Demuestra:
  1. Paletas por scanline (efecto degradado raster).
  2. Desplazamiento horizontal sinusoidal por scanline.
  3. Modulación de parámetros en el canal 1 de la APU.
  4. Decodificación de códigos Game Genie.
"""

import visemu
import math

def run():
    visemu.system.log("Iniciando efectos raster y modulación de hardware...")

    # 1. Configurar degradado Copper vertical
    visemu.video.set_scanline_gradient(0, 72, 20, 10, 60, 240, 100, 30)
    visemu.video.set_scanline_gradient(73, 143, 240, 100, 30, 10, 40, 90)

    # 2. Configurar onda sinusoidal por scanline
    for line in range(144):
        offset = int(math.sin(line * 0.15) * 4.0)
        visemu.video.set_scanline_scroll_x(line, offset)

    # 3. Efectos cinemáticos
    visemu.video.screen_flash(255, 255, 255, 200, frames=12)
    visemu.video.set_screen_shake(intensity=5.0, duration=0.3)

    # 4. Modulación de APU en tiempo real
    visemu.audio.set_channel_frequency(1, 440.0)
    visemu.audio.set_channel_duty(1, 2)
    visemu.audio.set_channel_envelope(1, volume=12, increase=False, sweep_step=2)

    # 5. Decodificador Game Genie
    res = visemu.cheats.add_game_genie("001-23A-BC4")
    visemu.system.log(f"Resultado Game Genie: {res}")

    # 6. Call Stack de CPU
    stack = visemu.cpu.get_call_stack()
    visemu.system.log(f"Llamadas activas en pila: {len(stack)}")

    # 7. Profiler de CPU
    visemu.cpu.start_profiler()
    visemu.cpu.step_instruction(20)
    hotspots = visemu.cpu.get_profiler_hotspots(top_n=5)
    visemu.system.log(f"Hotspots de CPU registrados: {len(hotspots)}")
    visemu.cpu.stop_profiler()

    visemu.ui.toast("Efectos Raster Activos", title="VisEmu", icon="", duration=4.0)
    visemu.system.log("Efectos raster y modulación completados.")

if __name__ == "__main__":
    run()
