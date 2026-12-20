#include "tremu/core.hpp"
#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <chrono>

int main(int argc, char* argv[]) {
    std::cout << "==========================================\n";
    std::cout << "  Tr_emu - Headless Core Engine (Fase 1)  \n";
    std::cout << "  Accesible-First consola portátil Emulator       \n";
    std::cout << "==========================================\n\n";

    if (argc < 2) {
        std::cout << "Uso: tremu_headless <archivo_rom.gb> [max_ciclos_en_millones]\n";
        return 1;
    }

    std::string rom_path = argv[1];
    uint64_t max_cycles = (argc >= 3) ? (std::stoull(argv[2]) * 1'000'000ULL) : 50'000'000ULL;

    std::ifstream file(rom_path, std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        std::cerr << "Error: No se pudo abrir la ROM: " << rom_path << "\n";
        return 1;
    }

    std::streamsize file_size = file.tellg();
    file.seekg(0, std::ios::beg);

    std::vector<uint8_t> rom_buffer(file_size);
    if (!file.read(reinterpret_cast<char*>(rom_buffer.data()), file_size)) {
        std::cerr << "Error al leer los datos de la ROM.\n";
        return 1;
    }

    std::cout << "Cargando ROM: " << rom_path << " (" << file_size << " bytes)...\n";

    auto core = tremu::core::create_emulator_core();

    // enviem el port serie a la consola per poder llegir la sortida dels tests de Blargg
    core->set_serial_callback([](char c) {
        std::cout << c << std::flush;
    });

    if (!core->load_rom(rom_buffer)) {
        std::cerr << "Error: La ROM no tiene una cabecera de consola portátil valida.\n";
        return 1;
    }

    std::cout << "ROM cargada con exito. Ejecutando nucleo headless (max " 
              << (max_cycles / 1'000'000ULL) << " M ciclos)...\n";
    std::cout << "------------------------------------------\n";

    auto start_time = std::chrono::high_resolution_clock::now();
    uint64_t cycles_executed = 0;

    while (cycles_executed < max_cycles) {
        cycles_executed += core->step_instruction();
    }

    auto end_time = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double> elapsed = end_time - start_time;

    std::cout << "\n------------------------------------------\n";
    std::cout << "Ejecucion completada.\n";
    std::cout << "Ciclos totales: " << cycles_executed << "\n";
    std::cout << "Tiempo transcurrido: " << elapsed.count() << " s\n";
    if (elapsed.count() > 0) {
        double mhz = (cycles_executed / 1'000'000.0) / elapsed.count();
        std::cout << "Velocidad de emulacion: " << mhz << " MHz (" 
                  << (mhz / 4.194304 * 100.0) << "% de la DMG original)\n";
    }

    return 0;
}
