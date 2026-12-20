#ifdef NDEBUG
#undef NDEBUG
#endif
#include "tremu/core.hpp"
#include "core/cartridge/cartridge.hpp"
#include <iostream>
#include <cassert>
#include <vector>

void test_clean_room_post_boot() {
    std::cout << "[TEST] Comprobando inicializacion Clean-Room Post-Boot...\n";
    auto core = tremu::core::create_emulator_core();
    
    // fem una ROM de prova amb la capçalera mínima
    std::vector<uint8_t> dummy_rom(0x8000, 0x00);
    dummy_rom[0x0147] = 0x00; // només ROM
    dummy_rom[0x0148] = 0x00; // 32KB
    dummy_rom[0x14D] = 0xE7;
    assert(core->load_rom(dummy_rom));

    auto regs = core->get_cpu_registers();
    assert(regs.a == 0x01);
    assert(regs.f == 0xB0);
    assert(regs.b == 0x00);
    assert(regs.c == 0x13);
    assert(regs.d == 0x00);
    assert(regs.e == 0xD8);
    assert(regs.h == 0x01);
    assert(regs.l == 0x4D);
    assert(regs.sp == 0xFFFE);
    assert(regs.pc == 0x0100);
    assert(regs.flag_z == true);
    assert(regs.flag_n == false);
    assert(regs.flag_h == true);
    assert(regs.flag_c == true);
    assert(regs.ime == false);
    assert(regs.halted == false);

    // registres I/O inicials després de la boot ROM
    assert(core->read_byte(0xFF04) > 0); // DIV en marxa
    assert(core->read_byte(0xFF40) == 0x91); // LCDC encès
    assert(core->read_byte(0xFF47) == 0xFC); // BGP inicial

    std::cout << "  -> PASADO: Registros y MMU coinciden con especificaciones post-boot oficiales.\n";
}

void test_memory_and_echo() {
    std::cout << "[TEST] Comprobando bus de memoria y Echo RAM...\n";
    auto core = tremu::core::create_emulator_core();

    // WRAM ($C000)
    core->write_byte(0xC000, 0x42);
    assert(core->read_byte(0xC000) == 0x42);
    // Echo RAM (0xE000 copia 0xC000)
    assert(core->read_byte(0xE000) == 0x42);

    // HRAM ($FF80)
    core->write_byte(0xFF80, 0x99);
    assert(core->read_byte(0xFF80) == 0x99);

    std::cout << "  -> PASADO: Mapeos de WRAM, Echo RAM y HRAM validados.\n";
}

void test_joypad_matrix() {
    std::cout << "[TEST] Comprobando matriz de Joypad accesible...\n";
    auto core = tremu::core::create_emulator_core();

    // triem els botons d'acció (bit 5 a 0 a 0xFF00)
    core->write_byte(0xFF00, 0x10); // bit 5 = 0, bit 4 = 1
    // sense prémer res, els 4 bits baixos són 1
    assert((core->read_byte(0xFF00) & 0x0F) == 0x0F);

    // premem el botó A
    core->set_button_state(tremu::core::Button::A, true);
    // el bit 0 ha de baixar a 0 (lògica inversa)
    assert((core->read_byte(0xFF00) & 0x01) == 0x00);

    // deixem anar A
    core->set_button_state(tremu::core::Button::A, false);
    assert((core->read_byte(0xFF00) & 0x01) == 0x01);

    std::cout << "  -> PASADO: Matriz de Joypad y lógica negativa validadas.\n";
}

void test_cpu_execution() {
    std::cout << "[TEST] Comprobando ejecucion basica de CPU (LD, ADD, JR)...\n";
    auto core = tremu::core::create_emulator_core();

    std::vector<uint8_t> test_rom(0x8000, 0x00);
    // a 0x0100 (on comença el joc després de la boot ROM):
    // 0x3E 0x05 : LD A, 5
    // 0x06 0x03 : LD B, 3
    // 0x80      : ADD A, B  (A = 8)
    // 0x76      : HALT
    test_rom[0x0100] = 0x3E; test_rom[0x0101] = 0x05;
    test_rom[0x0102] = 0x06; test_rom[0x0103] = 0x03;
    test_rom[0x0104] = 0x80;
    test_rom[0x0105] = 0x76;

    test_rom[0x14D] = 0xE7;
    assert(core->load_rom(test_rom));

    // executem les 4 instruccions
    core->step_instruction(); // LD A, 5
    core->step_instruction(); // LD B, 3
    core->step_instruction(); // ADD A, B
    core->step_instruction(); // HALT

    auto regs = core->get_cpu_registers();
    assert(regs.a == 0x08);
    assert(regs.b == 0x03);
    assert(regs.flag_z == false);
    assert(regs.flag_n == false);
    assert(regs.halted == true);

    std::cout << "  -> PASADO: Decodificacion y ejecucion de instrucciones aritmeticas correcta.\n";
}

static std::vector<uint8_t> make_rom(uint8_t type, uint8_t ram, uint8_t marker = 0) {
    std::vector<uint8_t> rom(0x8000, 0);
    rom[0x147] = type;
    rom[0x149] = ram;
    rom[0x200] = marker;
    rom[0x14D] = static_cast<uint8_t>(0xE7 - type - ram);
    return rom;
}

static void test_state_integrity() {
    auto core = tremu::core::create_emulator_core();
    const auto first = make_rom(3, 2);
    const auto second = make_rom(3, 2, 1);
    assert(core->load_rom(first));
    core->write_byte(0x0000, 0x0A);
    core->write_byte(0xA000, 0x77);
    core->write_byte(0xC000, 0x42);
    core->step_instruction();
    const auto saved = core->save_state();
    assert(!saved.empty());
    core->step_frame();
    core->clear_audio_buffer();
    const auto expected = core->save_state();
    assert(core->load_state(saved));
    core->step_frame();
    core->clear_audio_buffer();
    assert(core->save_state() == expected);
    auto bad = saved;
    bad.resize(bad.size() - 3);
    assert(!core->load_state(bad));
    assert(core->save_state() == expected);
    bad = saved;
    bad[100] ^= 0x55;
    assert(!core->load_state(bad));
    assert(core->save_state() == expected);
    assert(core->load_rom(second));
    core->write_byte(0x0000, 0x0A);
    assert(core->read_byte(0xA000) == 0);
    assert(!core->load_state(saved));
    assert(core->load_rom(make_rom(0, 0)));
    assert(core->get_ram_size() == 0);
    bad = first;
    bad[0x14D] ^= 1;
    assert(!core->load_rom(bad));
    assert(core->get_ram_size() == 0);
}

static void test_cartridge_hardware() {
    tremu::core::Cartridge cart;
    assert(cart.load(make_rom(6, 0)));
    assert(cart.get_ram_size() == 512);
    cart.write_rom(0, 0x0A);
    cart.write_ram(0xA000, 0xAB);
    assert(cart.read_ram(0xA200) == 0xFB);
    assert(cart.load(make_rom(0x10, 2)));
    cart.set_rtc_data({59, 59, 23, 255, 1});
    cart.tick(4194304);
    auto rtc = cart.get_rtc_data();
    assert(rtc.seconds == 0 && rtc.minutes == 0 && rtc.hours == 0 && rtc.day_low == 0 && rtc.day_high == 0x80);
    cart.set_rtc_data({0, 0, 0, 0, 0x40});
    cart.tick(4194304);
    assert(cart.get_rtc_data().seconds == 0);
}

int main() {
    std::cout << "==========================================\n";
    std::cout << "  Tr_emu - Suite de Tests de Nucleo (C++) \n";
    std::cout << "==========================================\n\n";

    test_clean_room_post_boot();
    test_memory_and_echo();
    test_joypad_matrix();
    test_cpu_execution();
    test_state_integrity();
    test_cartridge_hardware();

    std::cout << "\n==========================================\n";
    std::cout << "  TODAS LAS PRUEBAS UNITARIAS PASADAS CON EXITO!\n";
    std::cout << "==========================================\n";
    return 0;
}
