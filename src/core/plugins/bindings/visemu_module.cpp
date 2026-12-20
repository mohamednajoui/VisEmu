#include "core/plugins/visemu_bindings.hpp"
#include "bindings_common.hpp"

using namespace visemu::plugins;

NB_MODULE(visemu, m) {
    m.doc() = "Modulo nativo de VisEmu: API de C++ para scripts y plugins de Python";

    bind_system(m.def_submodule("system", "Control de la emulacion, savestates, velocidad, logs y callbacks por frame"));
    bind_ui(m.def_submodule("ui", "Widgets, temas y notificaciones de los plugins"));
    bind_settings(m.def_submodule("settings", "Lectura y escritura de la configuracion persistente"));
    bind_cartridge(m.def_submodule("cartridge", "ROM, SRAM, bancos MBC y reloj RTC del cartucho"));
    bind_memory(m.def_submodule("memory", "Lectura y escritura del bus de memoria y regiones de RAM"));
    bind_cheats(m.def_submodule("cheats", "Trucos: Game Genie, GameShark, congelar y buscar valores"));
    bind_cpu(m.def_submodule("cpu", "CPU SM83: registros, ejecucion paso a paso, breakpoints, simbolos y profiler"));
    bind_timer(m.def_submodule("timer", "Temporizador de hardware (DIV, TIMA, TMA, TAC)"));
    bind_ppu(m.def_submodule("ppu", "Registros PPU, OAM, tiles y capas"));
    bind_video(m.def_submodule("video", "Framebuffer, paletas y postprocesado de pantalla"));
    bind_drawing(m.def_submodule("drawing", "Primitivas de dibujo sobre la pantalla de juego"));
    bind_audio(m.def_submodule("audio", "APU, canales, volumen y grabacion de audio"));
    bind_input(m.def_submodule("input", "Botones, macros y raton"));
    bind_debug(m.def_submodule("debug", "Telemetria de depuracion de Node Studio"));
}
