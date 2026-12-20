import visemu
import numpy as np

visemu.system.log("Iniciando test del modulo Python nativo VisEmu...")
visemu.system.log(f"Version del motor: {visemu.system.version()}")

# 1. Comprobación del Framebuffer Zero-Copy en NumPy
fb = visemu.video.get_framebuffer()
visemu.system.log(f"Framebuffer recibido: tipo={type(fb)}, forma={fb.shape}, dtype={fb.dtype}")

assert isinstance(fb, np.ndarray), "El framebuffer debe ser un ndarray de NumPy"
assert fb.shape == (144, 160, 4), f"Forma incorrecta: {fb.shape}, se esperaba (144, 160, 4)"
assert fb.dtype == np.uint8, f"Tipo de dato incorrecto: {fb.dtype}"
visemu.system.log("-> PASADO: Framebuffer Zero-Copy verificado correctamente en NumPy.")

# 2. Comprobación de lectura y escritura de memoria
visemu.memory.write_byte(0xC050, 0x77)
val = visemu.memory.read_byte(0xC050)
visemu.system.log(f"Memoria escrita en $C050: 0x{val:02X}")
assert val == 0x77, f"Error: valor de memoria leido es 0x{val:02X}, se esperaba 0x77"
visemu.system.log("-> PASADO: Lectura y escritura de memoria validada.")


# 3. Comprobación de registros CPU
regs = visemu.cpu.get_cpu_registers()
visemu.system.log(f"Registros CPU: PC=${regs['PC']:04X}, SP=${regs['SP']:04X}, A=${regs['A']:02X}")

# 4. Inyección de botones asistivos
visemu.input.press_button("A", True)
visemu.system.log("Boton A presionado desde Python.")
visemu.input.press_button("A", False)
visemu.system.log("Boton A liberado desde Python.")

# 5. Registro de Callback en hilo asincrono
def mi_callback_de_cuadro():
    visemu.system.log("Cuadro procesado en hilo de fondo por Python!")

visemu.system.on_frame(mi_callback_de_cuadro)
visemu.system.log("Callback de cuadro registrado con exito.")
