"""
VisEmu Plugin: Modulador y Control de Sonido DMG en Tiempo Real.
Muestra el control individual de los 4 canales de hardware y volumen maestro.
"""
import visemu

visemu.system.log("=== MODULADOR DE AUDIO CONSOLA PORTÁTIL ===")

# 1. Consultar muestras del sintetizador
samples = visemu.audio.get_audio_samples()
visemu.system.log(f"Muestras de buffer capturadas: {len(samples)}")

# 2. Control dinámico de canales
# Canal 1: Pulso / Sweep
# Canal 2: Pulso
# Canal 3: Wave (bajos)
# Canal 4: Ruido (bateria/efectos)

visemu.audio.set_master_volume(0.85)
visemu.system.log("Volumen maestro fijado a 85%")

# Ejemplo: Aislar canal de melodía (Canal 1 y 2 activos, 3 y 4 silenciados)
visemu.audio.set_audio_channel(1, volume=1.0, muted=False)
visemu.audio.set_audio_channel(2, volume=1.0, muted=False)
visemu.audio.set_audio_channel(3, volume=0.5, muted=False)
visemu.audio.set_audio_channel(4, volume=0.3, muted=False)

visemu.ui.set_status_message("Ajustes de Sonido DMG Aplicados")
visemu.system.log("Mezcla de canales de sonido optimizada!")
