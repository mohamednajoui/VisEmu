"""
Exemple de cerca de valors a la WRAM (0xC000-0xDFFF) i congelar una adreça de memòria.
"""
import visemu

visemu.system.log("=== INICIANDO MOTOR DE TRUCOS GAME GENIE ===")
visemu.ui.toast("Motor de Trucos Activo", "Game Genie", "", 3.0, 255, 180, 0)

# congela el valor 0x63 (99) a l'adreça típica de vides (0xC000)
visemu.cheats.freeze_memory(0xC000, 99)
visemu.system.log("Truco activado: Vidas Infinitas (Fijado 99 en $C000)")

# prova de cerca en la WRAM
matches = visemu.cheats.search_memory(99, "wram")
visemu.system.log(f"Escáner de RAM: {len(matches)} direcciones con valor 99")

visemu.ui.set_status_message(f"Game Genie: Vidas Fijadas ($C000=99) | Matches: {len(matches)}")
