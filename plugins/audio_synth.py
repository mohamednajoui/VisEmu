"""
Control dels 4 canals de so de la Game Boy i del volum general.
"""
import visemu

visemu.system.log("=== MODULADOR DE AUDIO CONSOLA PORTÁTIL ===")

# llegim mostres del sintetitzador
samples = visemu.audio.get_audio_samples()
visemu.system.log(f"Muestras de buffer capturadas: {len(samples)}")

# control dels 4 canals
# canal 1: pols amb sweep
# canal 2: pols
# canal 3: ona (baixos)
# canal 4: soroll (efectes)

visemu.audio.set_master_volume(0.85)
visemu.system.log("Volumen maestro fijado a 85%")

# exemple: deixar només la melodia (canals 1 i 2 encesos, 3 i 4 silenciats)
visemu.audio.set_audio_channel(1, volume=1.0, muted=False)
visemu.audio.set_audio_channel(2, volume=1.0, muted=False)
visemu.audio.set_audio_channel(3, volume=0.5, muted=False)
visemu.audio.set_audio_channel(4, volume=0.3, muted=False)

visemu.ui.set_status_message("Ajustes de Sonido DMG Aplicados")
visemu.system.log("Mezcla de canales de sonido optimizada!")
