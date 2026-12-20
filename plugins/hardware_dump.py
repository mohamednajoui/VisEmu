"""
VisEmu Plugin: Diagnóstico y Volcado Completo de Hardware.
Inspecciona Cartucho, Memoria WRAM, VRAM, Sprites OAM y genera un reporte en consola.
"""
import visemu

visemu.system.log("==================================================")
visemu.system.log("      DIAGNÓSTICO INTEGRAL DE HARDWARE VISEMU     ")
visemu.system.log("==================================================")

# 1. Cartucho y MBC
cart = visemu.cartridge.get_cartridge_info()
visemu.system.log(f"Título: {cart.get('title', 'N/A')}")
visemu.system.log(f"Controlador MBC: {cart.get('type', 'ROM ONLY')}")
visemu.system.log(f"ROM: {cart.get('rom_size', 0):,} bytes | RAM: {cart.get('ram_size', 0):,} bytes")

# 2. CPU Registers
regs = visemu.cpu.get_cpu_registers()
visemu.system.log(f"CPU: AF=${regs['A']:02X}{regs['F']:02X} BC=${regs['B']:02X}{regs['C']:02X} DE=${regs['D']:02X}{regs['E']:02X} HL=${regs['H']:02X}{regs['L']:02X}")
visemu.system.log(f"Punteros: PC=${regs['PC']:04X} SP=${regs['SP']:04X} | Flags: Z={regs['Z']} N={regs['N']} H={regs['H_FLAG']} C={regs['C_FLAG']}")

# 3. Desensamblado de las siguientes instrucciones
curr_pc = regs['PC']
visemu.system.log("Desensamblado SM83:")
visemu.system.log(f"  -> {visemu.cpu.disassemble(curr_pc)}")
visemu.system.log(f"  -> {visemu.cpu.disassemble(curr_pc + 1)}")
visemu.system.log(f"  -> {visemu.cpu.disassemble(curr_pc + 2)}")

# 4. Sprites OAM
sprites = visemu.ppu.get_sprites()
active_sprites = [s for s in sprites if s['y'] > 0 and s['y'] < 160]
visemu.system.log(f"Sprites en pantalla: {len(active_sprites)} de 40 totales")

# 5. Captura y Estado
visemu.system.save_state(9) # Guardar en slot 9 como copia de seguridad
visemu.video.save_screenshot("diagnostico_pantalla.bmp")
visemu.ui.set_status_message(f"Diagnóstico completado | PC=${curr_pc:04X}")
visemu.system.log("==================================================")
visemu.system.log("  REPORTE COMPLETADO Y COPIA EN SLOT 9 GUARDADA   ")
visemu.system.log("==================================================")
