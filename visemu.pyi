"""Type hints y declaraciones para el módulo nativo visemu y sus submódulos."""
from typing import Any, Callable, Dict, List, Optional, Tuple, Union
import numpy as np

class _Audio:
    """Mezcla de canales APU, silenciamiento, modulación de frecuencias y notas."""
    def set_audio_ducking(self, active: bool, ducking_volume: float = -1.0) -> None:
        """Atenua o restaura el volumen de la musica (Audio Ducking) para lectores de pantalla o TTS"""
        ...

    def set_master_volume(self, volume: float) -> None:
        """Ajusta el volumen maestro (0.0 a 1.0)"""
        ...

    def set_master_mute(self, muted: bool) -> None:
        """Silencia o des-silencia el audio general"""
        ...

    def set_audio_channel(self, channel: int, volume: float = 1.0, muted: bool = False) -> None:
        """Controla individualmente el volumen y mute de los canales de sonido DMG (1-4)"""
        ...

    def get_audio_samples(self) -> List[Any]:
        """Devuelve las muestras de audio recientes como una lista de floats (-1.0 a 1.0)"""
        ...

    def get_apu_state(self) -> Dict[Any, Any]:
        """Devuelve el estado de los registros maestros del APU de audio ($FF24-$FF26)"""
        ...

    def get_master_volume(self) -> float:
        """Devuelve el volumen maestro actual"""
        ...

    def play_beep(self, frequency: float = 440.0, duration: float = 0.2, volume: float = 0.5, waveform: str = "square") -> None:
        """Sintetiza y reproduce un tono de audio ('square', 'sine', 'triangle', 'sawtooth', 'noise')"""
        ...

    def play_note(self, channel: int = 1, frequency: float = 440.0, duration: float = 0.2) -> None:
        """Reproduce una nota musical sintetizada"""
        ...

    def play_sound(self, samples: List[float]) -> None:
        """Inyecta un buffer de muestras de audio PCM estereo directo a la salida de sonido"""
        ...

    def get_audio_levels(self) -> Dict[Any, Any]:
        """Obtiene los niveles de volumen en tiempo real (0.0 a 1.0) de los 4 canales de la APU"""
        ...

    def set_channel_volume(self, channel: int, volume: float) -> None:
        """Ajusta el volumen individual de un canal de audio (1..4)"""
        ...

    def get_apu_registers(self) -> Dict[Any, Any]:
        """Devuelve un diccionario con los 21 registros de sonido de hardware APU ($FF10-$FF26)"""
        ...

    def set_apu_register(self, reg_name: str, value: int) -> bool:
        """Escribe en un registro APU por nombre ('NR10'..'NR52')"""
        ...

    def get_wave_ram(self) -> bytes:
        """Devuelve los 16 bytes de la tabla Wave RAM del Canal 3 ($FF30-$FF3F)"""
        ...

    def set_wave_ram(self, data: bytes) -> bool:
        """Sobrescribe los 16 bytes de Wave RAM del Canal 3 ($FF30-$FF3F)"""
        ...

    def synthesize_tone(self, frequency: float = 440.0, duration: float = 0.25, volume: float = 0.5, wave_type: str = "square", attack: float = 0.02, decay: float = 0.05) -> None:
        """Sintetiza un tono musical con envolvente ADSR ('square', 'sine', 'triangle', 'sawtooth', 'noise')"""
        ...

    def set_channel_mute(self, channel: int, muted: bool) -> None:
        """Silencia o reactiva un canal especifico de la APU (1 a 4)"""
        ...

    def play_sound_effect(self, preset_name: str) -> None:
        """Reproduce un efecto de sonido retro sintetizado ('coin', 'jump', 'laser', 'explosion', 'powerup', 'alert')"""
        ...

    def set_channel_panning(self, channel: int, left: bool, right: bool) -> None:
        """Controla el paneo estereo L/R individual para un canal de audio (1..4)"""
        ...

    def set_stereo_volume(self, left_volume: int, right_volume: int) -> None:
        """Ajusta el volumen maestro analogico estereo (0 a 7 por oido) mediante NR50"""
        ...

    def get_audio_waveform(self, num_samples: int = 256) -> np.ndarray:
        """Devuelve las ultimas N muestras de audio crudo como array NumPy 1D"""
        ...

    def set_channel_frequency(self, channel: int, frequency_hz: float) -> bool:
        """Modifica la frecuencia de tono en Hz de los canales 1, 2 o 3"""
        ...

    def set_channel_duty(self, channel: int, duty_mode: int) -> bool:
        """Modifica el ciclo de trabajo de ondas cuadradas (0: 12.5%, 1: 25%, 2: 50%, 3: 75%)"""
        ...

    def set_channel_envelope(self, channel: int, volume: int, increase: bool = False, sweep_step: int = 3) -> bool:
        """Modifica la envolvente de volumen analógica por hardware"""
        ...

    def export_audio_wav(self, filepath: str = "audio_dump.wav") -> bool:
        """Exporta las muestras de audio recientes a un archivo WAV PCM estereo"""
        ...

    def start_audio_recording(self, filepath: str = "visemu_recording.wav") -> bool:
        """Inicia la grabacion continua de audio del juego a un archivo WAV PCM estereo"""
        ...

    def stop_audio_recording(self) -> bool:
        """Detiene la grabacion continua de audio y guarda el archivo WAV en disco"""
        ...

    def is_recording_audio(self) -> bool:
        """Indica si actualmente se esta grabando audio continuo a disco"""
        ...

    def is_channel_muted(self, channel: int) -> bool:
        """Comprueba si un canal de audio APU esta silenciado"""
        ...

audio: _Audio

class _Cartridge:
    """Metadatos de ROM, controladores MBC, bancos de memoria y estados de guardado."""
    def get_cartridge_title(self) -> str:
        """Devuelve el titulo de la ROM cargada actualmente"""
        ...

    def get_cartridge_info(self) -> Dict[Any, Any]:
        """Devuelve un diccionario con metadatos completos del cartucho cargado"""
        ...

    def get_rom_data(self, offset: int = 0, length: int = 0) -> bytes:
        """Obtiene un segmento o la totalidad de los datos de la ROM"""
        ...

    def dump_rom(self, filepath: str) -> bool:
        """Guarda la ROM actual en disco"""
        ...

    def get_rom_bank(self) -> int:
        """Devuelve el indice del banco de ROM activo actualmente"""
        ...

    def get_ram_bank(self) -> int:
        """Devuelve el indice del banco de RAM de cartucho activo actualmente"""
        ...

    def set_rom_bank(self, bank: int) -> None:
        """Cambia manualmente el banco de ROM activo ($4000-$7FFF)"""
        ...

    def set_ram_bank(self, bank: int) -> None:
        """Cambia manualmente el banco de RAM de cartucho activo ($A000-$BFFF)"""
        ...

    def get_rom_bank_count(self) -> int:
        """Devuelve el numero total de bancos de 16KB que contiene la ROM"""
        ...

    def get_ram_bank_count(self) -> int:
        """Devuelve el numero total de bancos de RAM del cartucho"""
        ...

    def get_rtc(self) -> Dict[Any, Any]:
        """Obtiene los registros del reloj en tiempo real (RTC) del cartucho MBC3 (segundos, minutos, horas, dias)"""
        ...

    def set_rtc(self, seconds: int, minutes: int, hours: int, days: int = 0) -> None:
        """Modifica los datos del reloj en tiempo real (RTC) de la consola portátil (ej: adelantar la hora en un juego)"""
        ...

    def dump_sram(self, filepath: str) -> bool:
        """Guarda la partida guardada (SRAM / Save Game) en un archivo .sav"""
        ...

    def load_sram(self, filepath: str) -> bool:
        """Carga una partida guardada (.sav) directamente en la memoria SRAM del juego"""
        ...

    def get_sram(self) -> bytes:
        """Obtiene los bytes completos de la memoria SRAM de guardado"""
        ...

    def set_sram(self, data: bytes) -> None:
        """Sobrescribe la memoria SRAM del cartucho"""
        ...

    def get_cartridge_header(self) -> Dict[Any, Any]:
        """Devuelve un diccionario detallado con toda la cabecera oficial del cartucho ROM insertado"""
        ...

    def has_cartridge(self) -> bool:
        """Indica si hay un cartucho ROM cargado actualmente en el emulador"""
        ...

    def has_battery(self) -> bool:
        """Comprueba si el cartucho cargado dispone de bateria para guardado persistente"""
        ...

    def verify_rom_checksums(self) -> Dict[Any, Any]:
        """Calcula y verifica los checksums de cabecera ($014D) y global ($014E-$014F) de la ROM cargada"""
        ...

    def clear_sram(self, fill_value: int = 0xFF) -> bool:
        """Inicializa o formatea toda la memoria SRAM del cartucho con el byte indicado"""
        ...

    def read_rom_byte(self, offset: int) -> int:
        """Lee un byte directamente del buffer lineal completo de la ROM en el offset especificado"""
        ...

    def read_rom_word(self, offset: int) -> int:
        """Lee una palabra de 16 bits (Little-Endian) directamente del buffer lineal de la ROM"""
        ...

    def search_rom(self, pattern: bytes) -> List[Any]:
        """Busca una secuencia exacta de bytes a lo largo de todos los bancos de la ROM y devuelve sus offsets lineales"""
        ...

    def resolve_rom_offset(self, offset: int) -> Dict[Any, Any]:
        """Convierte un offset lineal de archivo ROM en su par (banco de 16KB, direccion CPU $0000-$7FFF)"""
        ...

cartridge: _Cartridge

class _Cheats:
    """Motor de trucos en memoria (Game Genie, GameShark, Memory Freeze y escáner RAM)."""
    def freeze_memory(self, address: int, value: int) -> None:
        """Fija un valor en memoria en cada cuadro (vidas infinitas, municion, etc.)"""
        ...

    def unfreeze_memory(self, address: int) -> None:
        """Libera una direccion de memoria congelada"""
        ...

    def is_memory_frozen(self, address: int) -> bool:
        """Comprueba si una direccion de memoria esta congelada"""
        ...

    def get_frozen_memory(self) -> Dict[Any, Any]:
        """Obtiene un diccionario con todas las direcciones de memoria congeladas"""
        ...

    def search_memory(self, value: int, region: str = "wram", is_16bit: bool = False) -> List[Any]:
        """Busca un valor de 8 o 16 bits en la memoria ('wram', 'hram', 'all') y devuelve las direcciones coincidentes"""
        ...

    def memory_snapshot(self) -> None:
        """Guarda una instantanea de la memoria como referencia para comparaciones diferenciales"""
        ...

    def memory_diff(self, comparator: str = "==", value: int = 0, delta: int = 0) -> List[Any]:
        """Busqueda diferencial en memoria ('==', '!=', '>', '<', '+=', '-=', 'val') para creacion de trucos"""
        ...

    def apply_gameshark(self, code: str) -> Dict[Any, Any]:
        """Decodifica y activa un codigo GameShark / Action Replay de 8 digitos hexadecimales (ej: '019934C0')"""
        ...

    def get_active_cheats(self) -> List[Any]:
        """Devuelve la lista de todos los trucos de memoria y congelamientos activos"""
        ...

    def clear_cheats(self) -> None:
        """Desactiva y elimina todos los trucos activos"""
        ...

    def add_freeze_cheat(self, name: str, address: int, value: int) -> None:
        """Fija continuamente un valor en memoria bajo un nombre identificativo"""
        ...

    def add_game_genie(self, code: str) -> Dict[Any, Any]:
        """Registra y aplica un truco Game Genie"""
        ...

    def disable_cheat(self, name: str) -> bool:
        """Desactiva un truco activo especifico por nombre"""
        ...

    def enable_cheat(self, name: str) -> bool:
        """Reactiva un truco previamente desactivado por nombre"""
        ...

    def get_named_cheats(self) -> List[Any]:
        """Devuelve la lista detallada de trucos con nombre"""
        ...

    def has_cheat(self, name: str) -> bool:
        """Comprueba si un truco con el nombre indicado se encuentra registrado"""
        ...

    def encode_game_genie(self, address: int, value: int, compare: int = -1) -> str:
        """Codifica un parche de ROM en un codigo Game Genie de 6 o 9 digitos (ej: '001-23A-BC4')"""
        ...

    def encode_gameshark(self, address: int, value: int, bank: int = 1) -> str:
        """Codifica una direccion de RAM y valor en un codigo GameShark de 8 digitos hexadecimales"""
        ...

cheats: _Cheats

class _Cpu:
    """Inspección y manipulación de registros SM83, banderas, pasos y desensamblado."""
    def get_cpu_registers(self) -> Dict[Any, Any]:
        """Devuelve un diccionario con los registros y flags actuales de la CPU"""
        ...

    def get_cpu_register(self, reg_name: str) -> int:
        """Obtiene el valor actual de un registro de CPU por nombre"""
        ...

    def set_cpu_register(self, reg_name: str, value: int) -> None:
        """Modifica el valor de un registro de CPU (PC, SP, A, B, C, D, E, H, L)"""
        ...

    def disassemble(self, address: int) -> str:
        """Desensambla la instruccion ubicada en la direccion especificada"""
        ...

    def disassemble_pc(self) -> str:
        """Desensambla la instruccion actual apuntada por el contador de programa (PC)"""
        ...

    def get_cycle_count(self) -> int:
        """Devuelve el total de ciclos T de CPU ejecutados"""
        ...

    def get_interrupts(self) -> Dict[Any, Any]:
        """Devuelve el estado de los registros de interrupciones IE ($FFFF) e IF ($FF0F)"""
        ...

    def add_breakpoint(self, address: int) -> None:
        """Agrega un punto de interrupcion (breakpoint) en la direccion PC"""
        ...

    def remove_breakpoint(self, address: int) -> None:
        """Elimina un punto de interrupcion (breakpoint)"""
        ...

    def clear_breakpoints(self) -> None:
        """Elimina todos los puntos de interrupcion"""
        ...

    def get_breakpoints(self) -> List[Any]:
        """Devuelve una lista de las direcciones con breakpoints activos"""
        ...

    def get_cpu_state(self) -> Dict[Any, Any]:
        """Devuelve un diccionario detallado con registros y banderas de la CPU SM83"""
        ...

    def set_cpu_registers(self, **kwargs: int) -> None:
        """Modifica registros de CPU mediante argumentos clave (a=0xFF, pc=0x0150, etc.)"""
        ...

    def disassemble_range(self, start_addr: int, count: int = 5) -> List[Any]:
        """Desensambla N instrucciones consecutivas a partir de una direccion avanzando por la longitud real de cada instruccion"""
        ...

    def get_instruction_length(self, address: int) -> int:
        """Obtiene la longitud en bytes (1..3) de la instruccion ubicada en la direccion especificada"""
        ...

    def set_pc(self, address: int) -> None:
        """Establece directamente el contador de programa (PC)"""
        ...

    def set_sp(self, address: int) -> None:
        """Establece directamente el puntero de pila (SP)"""
        ...

    def set_cpu_flag(self, flag: str, value: bool) -> None:
        """Modifica individualmente una bandera de la CPU ('z', 'n', 'h', 'c')"""
        ...

    def get_cpu_flag(self, flag: str) -> bool:
        """Devuelve el estado booleano de una bandera de la CPU ('z', 'n', 'h', 'c')"""
        ...

    def step_instruction(self, count: int = 1) -> None:
        """Avanza la ejecucion de la CPU N instrucciones SM83"""
        ...

    def step_frame(self, count: int = 1) -> None:
        """Avanza la ejecucion N fotogramas completos de juego"""
        ...

    def get_call_stack(self) -> List[Any]:
        """Reconstruye la pila de llamadas (Call Stack) activa de la CPU"""
        ...

    def start_profiler(self) -> None:
        """Inicia el profiler de instrucciones SM83 para detectar puntos calientes (hotspots)"""
        ...

    def stop_profiler(self) -> None:
        """Detiene el profiler de instrucciones"""
        ...

    def reset_profiler(self) -> None:
        """Limpia las estadisticas acumuladas del profiler"""
        ...

    def is_profiler_active(self) -> bool:
        """Indica si el profiler de instrucciones SM83 se encuentra activo"""
        ...

    def get_profiler_hotspots(self, top_n: int = 10) -> List[Any]:
        """Devuelve las subrutinas e instrucciones mas ejecutadas por la CPU"""
        ...

    def trigger_interrupt(self, name: str) -> bool:
        """Fuerza el disparo de una interrupcion de hardware ('vblank', 'stat', 'timer', 'serial', 'joypad')"""
        ...

    def add_symbol(self, address: int, name: str) -> None:
        """Registra una etiqueta o nombre de función para una dirección de memoria"""
        ...

    def load_symbols(self, symbols_or_path: Union[str, Dict[int, str]]) -> bool:
        """Carga simbolos desde un archivo (.sym de RGBDS/WLA) o diccionario {direccion: 'nombre'}"""
        ...

    def get_symbol(self, address: int) -> str:
        """Obtiene el nombre simbolico registrado para una direccion de memoria"""
        ...

    def get_symbol_address(self, name: str) -> int:
        """Obtiene la direccion de memoria correspondiente a un simbolo (-1 si no existe)"""
        ...

    def clear_symbols(self) -> None:
        """Elimina todos los simbolos registrados"""
        ...

    def get_all_symbols(self) -> Dict[Any, Any]:
        """Devuelve un diccionario con todos los simbolos registrados {direccion: nombre}"""
        ...

    def disassemble_symbolic(self, address: int) -> str:
        """Desensambla la instruccion en la direccion indicada resolviendo simbolos registrados"""
        ...

    def set_interrupt_enable(self, vblank: bool = True, stat: bool = False, timer: bool = False, serial: bool = False, joypad: bool = False) -> None:
        """Configura el registro de habilitacion de interrupciones IE ($FFFF)"""
        ...

    def set_interrupt_flags(self, vblank: bool = False, stat: bool = False, timer: bool = False, serial: bool = False, joypad: bool = False) -> None:
        """Configura directamente las banderas de peticion de interrupcion IF ($FF0F)"""
        ...

    def has_breakpoint(self, address: int) -> bool:
        """Comprueba si existe un punto de interrupcion activo en la direccion PC indicada"""
        ...

    def read_stack(self, count: int = 8) -> List[Any]:
        """Lee N palabras de 16 bits desde la cima actual de la pila de hardware (SP)"""
        ...

    def push_stack(self, value: int) -> None:
        """Apila una palabra de 16 bits en la pila de hardware decrementando SP en 2 bytes"""
        ...

    def pop_stack(self) -> int:
        """Desapila y devuelve la palabra de 16 bits en la cima de la pila incrementando SP en 2 bytes"""
        ...

cpu: _Cpu

class _Debug:
    """Puntos de interrupción por hardware, supervisión de bus y trazas de ejecución."""
    def hit_node(self, node_id: int) -> None:
        """Notifica la ejecución de un nodo visual para iluminación en vivo"""
        ...

    def hit_link(self, link_id: int) -> None:
        """Notifica el flujo por un cable visual para animación de pulso"""
        ...

    def set_pin_value(self, pin_id: int, value: str) -> None:
        """Actualiza el valor en vivo de un pin inspeccionado"""
        ...

    def get_pin_value(self, pin_id: int) -> str:
        """Obtiene el último valor registrado en un pin inspeccionado"""
        ...

    def has_breakpoint(self, node_id: int) -> bool:
        """Comprueba si un nodo tiene un punto de interrupción activo"""
        ...

    def set_breakpoint(self, node_id: int, enabled: bool = True) -> None:
        """Activa o desactiva un punto de interrupción en un nodo visual"""
        ...

    def toggle_breakpoint(self, node_id: int) -> None:
        """Alterna el estado del punto de interrupción en un nodo visual"""
        ...

    def get_breakpoints(self) -> List[Any]:
        """Devuelve la lista ordenada de IDs de nodos con puntos de interrupción activos"""
        ...

    def break_at(self, node_id: int, name: str = "") -> None:
        """Pausa el emulador al alcanzar un breakpoint visual"""
        ...

    def resume(self) -> None:
        """Reanuda la ejecución tras pausar en un breakpoint"""
        ...

    def step(self) -> None:
        """Solicita avanzar un paso de ejecución desde el depurador visual de nodos"""
        ...

    def is_paused(self) -> bool:
        """Indica si la ejecución está congelada en un punto de interrupción"""
        ...

    def get_paused_node(self) -> Dict[Any, Any]:
        """Devuelve información sobre el nodo donde se encuentra detenida la ejecución"""
        ...

    def set_pin_watched(self, pin_id: int, watched: bool = True) -> None:
        """Marca o desmarca un pin para observación en vivo"""
        ...

    def is_pin_watched(self, pin_id: int) -> bool:
        """Comprueba si un pin está marcado para observación en vivo"""
        ...

    def get_watched_pins(self) -> List[Any]:
        """Devuelve la lista ordenada de IDs de pines observados"""
        ...

    def get_node_pulse(self, node_id: int) -> float:
        """Obtiene la intensidad actual del pulso luminoso de un nodo (0.0 a 0.5)"""
        ...

    def get_link_pulse(self, link_id: int) -> float:
        """Obtiene la intensidad actual del pulso luminoso de un enlace (0.0 a 0.6)"""
        ...

    def is_node_active(self, node_id: int) -> bool:
        """Indica si un nodo presenta pulso luminoso de ejecucion activo (> 0.01)"""
        ...

    def is_link_active(self, link_id: int) -> bool:
        """Indica si un cable visual presenta pulso luminoso de flujo activo (> 0.01)"""
        ...

    def toggle_pin_watched(self, pin_id: int) -> None:
        """Alterna el estado de observacion en vivo de un pin del grafo"""
        ...

    def update_timers(self, delta_time: float) -> None:
        """Avanza el decaimiento temporal de los pulsos luminosos de nodos y enlaces"""
        ...

    def clear(self) -> None:
        """Limpia todos los estados de telemetría, breakpoints y pines observados del depurador visual"""
        ...

debug: _Debug

class _Drawing:
    """Primitivas de dibujo vectorial sobre la pantalla (cajas HUD, textos, barras de vida)."""
    def draw_detection_box(self, x: float, y: float, w: float, h: float, label: str = "", r: int = 0, g: int = 255, b: int = 128, a: int = 255) -> None:
        """Dibuja un rectangulo de deteccion asistiva sobre la pantalla de juego (para OCR o IA)"""
        ...

    def draw_text(self, x: float, y: float, text: str, r: int = 255, g: int = 255, b: int = 255, a: int = 255, scale: float = 1.0) -> None:
        """Dibuja texto sobre la pantalla de juego"""
        ...

    def draw_line(self, x1: float, y1: float, x2: float, y2: float, r: int = 0, g: int = 255, b: int = 0, a: int = 255, thickness: float = 1.5) -> None:
        """Dibuja una linea vectorial sobre la pantalla"""
        ...

    def draw_circle(self, cx: float, cy: float, radius: float, r: int = 255, g: int = 0, b: int = 0, a: int = 255, filled: bool = False, thickness: float = 1.5) -> None:
        """Dibuja un circulo vectorial sobre la pantalla"""
        ...

    def clear_drawings(self) -> None:
        """Elimina todas las figuras, textos y cajas HUD dibujadas"""
        ...

    def draw_rect(self, x: float, y: float, w: float, h: float, r: int = 0, g: int = 255, b: int = 0, a: int = 255, filled: bool = False, thickness: float = 1.5, radius: float = 0.0) -> None:
        """Dibuja un rectangulo vectorial sobre la pantalla"""
        ...

    def draw_health_bar(self, x: float, y: float, w: float, h: float, current: float, max_val: float, fill_color: int = 0x00FF00, bg_color: int = 0x333333) -> None:
        """Dibuja una barra de salud o progreso visual sobre la pantalla"""
        ...

    def draw_triangle(self, x1: float, y1: float, x2: float, y2: float, x3: float, y3: float, r: int = 0, g: int = 255, b: int = 255, a: int = 255, filled: bool = False, thickness: float = 1.5) -> None:
        """Dibuja un triangulo sobre la pantalla"""
        ...

    def draw_pixel(self, x: float, y: float, r: int = 255, g: int = 255, b: int = 255, a: int = 255) -> None:
        """Dibuja un pixel en la capa superpuesta"""
        ...

    def draw_rect_filled(self, x: float, y: float, w: float, h: float, color: int = 0x00FF00, radius: float = 0.0) -> None:
        """Dibuja un rectangulo relleno con esquinas redondeadas sobre la pantalla"""
        ...

    def draw_circle_filled(self, center_x: float, center_y: float, radius: float, color: int = 0x00FF00) -> None:
        """Dibuja un circulo relleno sobre la pantalla"""
        ...

    def draw_vision_box(self, x: float, y: float, w: float, h: float, label: str = "", confidence: float = 1.0, color: int = 0x00FF00) -> None:
        """Dibuja un cuadro de deteccion con etiqueta y porcentaje de confianza en la pantalla"""
        ...

    def draw_grid(self, cell_w: float = 8.0, cell_h: float = 8.0, r: int = 255, g: int = 255, b: int = 255, a: int = 60, thickness: float = 1.0) -> None:
        """Dibuja una cuadricula de mosaicos o coordenadas sobre el LCD de 160x144"""
        ...

    def draw_crosshair(self, x: float, y: float, size: float = 4.0, r: int = 255, g: int = 50, b: int = 50, a: int = 255, thickness: float = 1.0) -> None:
        """Dibuja un marcador de mira (crosshair) en las coordenadas (x, y) de la pantalla"""
        ...

    def get_overlay_counts(self) -> Dict[Any, Any]:
        """Devuelve el recuento actual de primitivas graficas activas en la capa superpuesta"""
        ...

    def draw_polygon(self, points: Any, r: int = 0, g: int = 255, b: int = 255, a: int = 255, closed: bool = True, thickness: float = 1.5) -> None:
        """Dibuja una polilinea o poligono cerrado conectando una secuencia de puntos (x, y)"""
        ...

    def draw_arrow(self, x1: float, y1: float, x2: float, y2: float, r: int = 0, g: int = 255, b: int = 128, a: int = 255, thickness: float = 1.5, head_size: float = 4.0) -> None:
        """Dibuja una flecha direccional desde (x1, y1) hasta (x2, y2) sobre la pantalla"""
        ...

    def draw_progress_ring(self, center_x: float, center_y: float, radius: float, progress: float, r: int = 0, g: int = 255, b: int = 128, a: int = 255, thickness: float = 2.0, segments: int = 16) -> None:
        """Dibuja un arco circular de progreso (0.0 a 1.0) alrededor de (center_x, center_y)"""
        ...

drawing: _Drawing

class _Input:
    """Inyección de botones por frame y coordenadas de cursor sobre la pantalla."""
    def press_button(self, button_name: str, pressed: bool = True) -> None:
        """Presiona un boton de la consola ('A', 'B', 'UP', 'DOWN', 'LEFT', 'RIGHT', 'SELECT', 'START')"""
        ...

    def release_button(self, button_name: str) -> None:
        """Libera un boton de la consola"""
        ...

    def set_latch(self, button_name: str, enabled: bool = True) -> None:
        """Activa o desactiva la fijacion (latch / toggle) de un boton"""
        ...

    def set_autofire(self, button_name: str, enabled: bool = True, rate_hz: float = 10.0) -> None:
        """Activa o desactiva la rafaga continua (Auto-fire) de un boton a la frecuencia dada"""
        ...

    def set_dwell(self, button_name: str, seconds: float = 0.8) -> None:
        """Configura el tiempo de fijacion de mirada/cursor (Dwell time) para un boton"""
        ...

    def release_all_latches(self) -> None:
        """Libera todos los botones fijados por Latch / Toggle"""
        ...

    def get_input_state(self) -> Dict[Any, Any]:
        """Devuelve un diccionario con el estado actual de los 8 botones de control"""
        ...

    def is_button_pressed(self, button_name: str) -> bool:
        """Comprueba si un boton fisico o virtual esta presionado"""
        ...

    def start_input_recording(self) -> None:
        """Inicia la grabacion fotograma a fotograma de las entradas del mando (TAS / Speedruns)"""
        ...

    def stop_input_recording(self) -> List[Any]:
        """Detiene la grabacion de entradas y devuelve la lista de pulsaciones por fotograma"""
        ...

    def is_recording_inputs(self) -> bool:
        """Comprueba si la grabacion de entradas Joypad esta activa"""
        ...

    def play_input_macro(self, macro_masks: List[Any]) -> None:
        """Reproduce una secuencia de entradas Joypad (macro TAS) fotograma a fotograma"""
        ...

    def get_mouse(self) -> Dict[Any, Any]:
        """Devuelve las coordenadas del cursor proyectadas en el LCD consola portátil (0..159, 0..143) y estado de clics"""
        ...

    def inject_joypad(self, buttons: Dict[Any, Any]) -> None:
        """Inyecta un estado atomico de controles de botones para el siguiente fotograma (agentes de IA)"""
        ...

    def release_all_buttons(self) -> None:
        """Libera inmediatamente todas las teclas y botones pulsados"""
        ...

    def is_latched(self, button_name: str) -> bool:
        """Comprueba si un boton se encuentra fijado por modo Latch / Toggle"""
        ...

    def get_dwell_progress(self, button_name: str) -> float:
        """Obtiene el progreso de activacion por fijacion de mirada/cursor (Dwell) de 0.0 a 1.0"""
        ...

    def set_hover(self, button_name: str, hovering: bool = True) -> None:
        """Actualiza el estado de posicionamiento del cursor o mirada (Hover) sobre un boton virtual para activacion Dwell"""
        ...

    def get_button_config(self, button_name: str) -> Dict[Any, Any]:
        """Devuelve la configuracion asistiva actual de un boton (latch, autofire, dwell)"""
        ...

    def set_orthogonal_dpad(self, enabled: bool) -> None:
        """Activa o desactiva el bloqueo ortogonal de 4 direcciones en la cruceta D-Pad"""
        ...

    def is_orthogonal_dpad(self) -> bool:
        """Indica si el bloqueo ortogonal de 4 direcciones en la cruceta D-Pad esta activo"""
        ...

    def get_joypad_mask(self) -> int:
        """Devuelve la mascara binaria de 8 bits (0x00..0xFF) con el estado de todos los botones activos"""
        ...

    def get_joypad_register(self) -> Dict[Any, Any]:
        """Lee y decodifica el registro hardware P1/JOYP ($FF00) de seleccion de matriz del mando"""
        ...

    def tap_button(self, button_name: str, hold_frames: int = 1, release_frames: int = 1) -> None:
        """Encola una pulsacion determinista (tap) de un boton durante hold_frames seguida de release_frames en reposo"""
        ...

    def reset_pipeline(self) -> None:
        """Reinicia por completo el pipeline de entrada asistiva (latches, autofire, dwell y botones pulsados)"""
        ...

    def get_controls_settings(self) -> Dict[Any, Any]:
        """Obtiene los parametros globales de configuracion de controles y accesibilidad"""
        ...

    def set_controls_settings(self, default_dwell_time: Optional[float] = None, default_autofire_rate: Optional[float] = None, switch_scan_interval: Optional[float] = None, orthogonal_dpad_lock: Optional[bool] = None) -> None:
        """Actualiza selectivamente los parametros globales de controles y accesibilidad"""
        ...

input: _Input

class _Memory:
    """Lectura, escritura de bytes, palabras de 16 bits y manipulación directa de bits."""
    def read_byte(self, address: int) -> int:
        """Lee un byte de cualquier direccion de memoria ($0000-$FFFF)"""
        ...

    def read_bit(self, address: int, bit: int) -> bool:
        """Lee el estado booleano de un bit (0..7) en una direccion de memoria"""
        ...

    def write_byte(self, address: int, value: int) -> None:
        """Escribe un byte en la memoria de la consola portátil"""
        ...

    def write_bit(self, address: int, bit: int, value: bool) -> None:
        """Modifica un bit individual (0..7) en una direccion de memoria"""
        ...

    def get_vram(self) -> bytes:
        """Obtiene los 8 KB de VRAM como bytes"""
        ...

    def get_wram(self) -> bytes:
        """Obtiene los 8 KB de WRAM como bytes"""
        ...

    def get_hram(self) -> bytes:
        """Obtiene los 127 bytes de HRAM ($FF80-$FFFE)"""
        ...

    def get_oam(self) -> bytes:
        """Obtiene los 160 bytes de la tabla de atributos de sprites OAM ($FE00-$FE9F)"""
        ...

    def toggle_bit(self, address: int, bit: int) -> bool:
        """Invierte un bit individual (0..7) en una direccion de memoria y devuelve su nuevo estado"""
        ...

    def read_word(self, address: int) -> int:
        """Lee una palabra de 16 bits (Little-Endian) del bus"""
        ...

    def write_word(self, address: int, value: int) -> None:
        """Escribe una palabra de 16 bits (Little-Endian) en el bus"""
        ...

    def read_string(self, address: int, max_len: int = 32) -> str:
        """Lee una cadena de caracteres terminada en null de la memoria"""
        ...

    def write_string(self, address: int, text: str) -> None:
        """Escribe una cadena de texto terminada en null en la memoria"""
        ...

    def read_int16(self, address: int, signed: bool = True) -> int:
        """Lee un entero de 16 bits de la memoria"""
        ...

    def write_int16(self, address: int, value: int) -> None:
        """Escribe un entero de 16 bits en la memoria"""
        ...

    def read_int32(self, address: int, signed: bool = False) -> int:
        """Lee un entero de 32 bits de la memoria"""
        ...

    def write_int32(self, address: int, value: int) -> None:
        """Escribe un entero de 32 bits en la memoria"""
        ...

    def get_memory_dump(self) -> bytes:
        """Vuelca la totalidad de los 64 KB de espacio direccionable de la consola portátil como bytes"""
        ...

    def read_bytes(self, address: int, count: int) -> bytes:
        """Lee un bloque secuencial de N bytes de la memoria"""
        ...

    def write_bytes(self, address: int, data: bytes) -> None:
        """Escribe un bloque secuencial de bytes en la memoria"""
        ...

    def get_memory_map_info(self) -> Dict[Any, Any]:
        """Devuelve la descripcion de las regiones de memoria y bancos activos del mapa consola portátil"""
        ...

    def add_write_watchpoint(self, address: int, callback: Callable[[int, bool, int, int], None]) -> None:
        """Invoca callback(address, is_write, value, pc) tras una escritura en la direccion indicada"""
        ...

    def add_watchpoint(self, address: int, on_read: bool = True, on_write: bool = True, callback: Optional[Callable[[int, bool, int, int], None]] = None) -> None:
        """Supervisa lecturas o escrituras en una direccion de memoria"""
        ...

    def remove_watchpoint(self, address: int) -> None:
        """Elimina un watchpoint activo"""
        ...

    def clear_watchpoints(self) -> None:
        """Elimina todos los watchpoints activos"""
        ...

    def get_watchpoint_hits(self) -> List[Any]:
        """Devuelve y vacia la lista de accesos detectados a direcciones observadas"""
        ...

    def fill_memory(self, address: int, length: int, value: int) -> None:
        """Rellena un rango contiguo de memoria con un valor byte constante"""
        ...

    def copy_memory(self, src_address: int, dst_address: int, length: int) -> None:
        """Copia un bloque de bytes entre dos regiones de memoria de forma segura ante solapamientos"""
        ...

    def find_pattern(self, pattern: bytes, start_address: int = 0x0000, end_address: int = 0xFFFF) -> List[Any]:
        """Busca una secuencia exacta de bytes en el rango de memoria indicado y devuelve las direcciones coincidentes"""
        ...

    def compute_crc32(self, start_address: int = 0x0000, end_address: int = 0xFFFF) -> int:
        """Calcula la suma de verificacion CRC32 (IEEE 802.3) sobre el rango de memoria especificado"""
        ...

    def xor_memory(self, address: int, length: int, key: int) -> None:
        """Aplica una operacion logica XOR byte a byte sobre un rango contiguo de memoria"""
        ...

    def read_bcd(self, address: int, byte_count: int = 1, big_endian: bool = True) -> int:
        """Lee un valor numerico codificado en decimal binario (BCD) de 1 a 4 bytes"""
        ...

    def write_bcd(self, address: int, value: int, byte_count: int = 1, big_endian: bool = True) -> None:
        """Escribe un entero positivo en formato decimal binario (BCD) de 1 a 4 bytes en memoria"""
        ...

memory: _Memory

class _Ppu:
    """Inspección de capas de renderizado, scroll (SCX, SCY, WX, WY), baldosas y sprites OAM."""
    def get_oam(self) -> bytes:
        """Obtiene los 160 bytes de OAM (atributos de sprites)"""
        ...

    def get_sprites(self) -> List[Any]:
        """Devuelve una lista con los 40 sprites de OAM con sus coordenadas, patron y atributos"""
        ...

    def get_tile(self, tile_id: int) -> np.ndarray:
        """Devuelve una matriz NumPy 8x8 con los indices de color (0..3) del mosaico indicado (0..383)"""
        ...

    def get_tile_data(self, tile_id: int) -> bytes:
        """Devuelve los 16 bytes de datos crudos (2bpp) del mosaico en VRAM (0..383)"""
        ...

    def get_background_map(self, map_index: int = 0) -> np.ndarray:
        """Devuelve una matriz NumPy 32x32 con los indices de mosaico del fondo"""
        ...

    def get_ppu_registers(self) -> Dict[Any, Any]:
        """Devuelve un diccionario completo con todos los registros de hardware PPU ($FF40-$FF4B)"""
        ...

    def get_scroll(self) -> Dict[Any, Any]:
        """Devuelve las posiciones de scroll y ventana: scx, scy, wx, wy"""
        ...

    def set_scroll(self, scx: Optional[int] = None, scy: Optional[int] = None, wx: Optional[int] = None, wy: Optional[int] = None) -> None:
        """Modifica las coordenadas de desplazamiento (scroll) o ventana"""
        ...

    def get_window_map(self) -> np.ndarray:
        """Devuelve una matriz NumPy 32x32 con los mosaicos de la ventana (Window)"""
        ...

    def set_sprite(self, index: int, x: int, y: int, tile: int, flags: int = 0) -> None:
        """Modifica directamente las propiedades de un sprite en la memoria OAM"""
        ...

    def set_tile(self, map_index: int, x: int, y: int, tile_id: int) -> None:
        """Modifica una baldosa en el mapa de fondo o ventana (0: $9800, 1: $9C00)"""
        ...

    def set_tile_data(self, tile_id: int, tile_bytes: bytes) -> None:
        """Escribe directamente los 16 bytes de un mosaico (tile 8x8 2bpp) en VRAM ($8000-$97FF, indice 0..383)"""
        ...

    def get_scanline(self) -> int:
        """Devuelve la linea de escaneo actual de la PPU (LY, $FF44)"""
        ...

    def set_ppu_register(self, address: int, value: int) -> None:
        """Modifica directamente un registro de hardware del PPU"""
        ...

    def set_layer_visible(self, layer: str, visible: bool) -> None:
        """Muestra u oculta capas graficas ('bg', 'window', 'sprites')"""
        ...

    def is_layer_visible(self, layer: str) -> bool:
        """Indica si una capa ('bg', 'window', 'sprites') esta visible"""
        ...

    def get_layer_visibility(self) -> Dict[Any, Any]:
        """Obtiene la visibilidad de todas las capas PPU (bg, window, sprites)"""
        ...

    def get_all_tiles(self) -> np.ndarray:
        """Devuelve una matriz NumPy 3D (384, 8, 8) con todos los mosaicos en VRAM"""
        ...

    def get_sprite(self, index: int) -> Dict[Any, Any]:
        """Obtiene los atributos completos de un unico sprite en OAM (0..39)"""
        ...

    def get_tile_at(self, map_index: int, x: int, y: int) -> int:
        """Lee el indice de baldosa en las coordenadas (x, y) [0..31] del mapa de fondo o ventana (0: $9800, 1: $9C00)"""
        ...

    def get_lyc(self) -> int:
        """Devuelve el valor actual del registro de comparacion de scanline LYC ($FF45)"""
        ...

    def set_lyc(self, lyc: int) -> None:
        """Configura el registro de comparacion de scanline LYC ($FF45)"""
        ...

    def get_palette_registers(self) -> Dict[Any, Any]:
        """Devuelve los registros de paleta DMG (BGP, OBP0, OBP1) y sus indices de sombreado decodificados [0..3]"""
        ...

    def set_palette_registers(self, bgp: Optional[int] = None, obp0: Optional[int] = None, obp1: Optional[int] = None) -> None:
        """Configura los registros de paleta de hardware DMG BGP ($FF47), OBP0 ($FF48) y OBP1 ($FF49)"""
        ...

ppu: _Ppu

class _Settings:
    """Acceso genérico a los parámetros de configuración persistentes de VisEmu."""
    def get_setting(self, section: str, key: str) -> str:
        """Obtiene un valor de configuracion por seccion y clave"""
        ...

    def set_setting(self, section: str, key: str, value: str) -> None:
        """Establece un valor de configuracion"""
        ...

    def save_settings(self, filepath: str = "visemu_settings.ini") -> bool:
        """Guarda la configuracion en el archivo INI en disco"""
        ...

    def load_settings(self, filepath: str = "visemu_settings.ini") -> bool:
        """Carga la configuracion desde un archivo INI en disco"""
        ...

    def reset_settings(self) -> None:
        """Restablece todos los ajustes a los valores de fabrica"""
        ...

    def get_all_settings(self) -> Dict[Any, Any]:
        """Devuelve un diccionario estructurado con todas las secciones de configuracion activas"""
        ...

    def get_plugin_settings(self) -> Dict[Any, Any]:
        """Obtiene la configuracion especifica del subsistema de plugins y accesibilidad"""
        ...

    def set_plugin_settings(self, worker_target_fps: Optional[int] = None, show_vision_overlay: Optional[bool] = None, tts_speech_rate: Optional[float] = None, auto_run_on_rom_load: Optional[bool] = None) -> None:
        """Actualiza selectivamente los ajustes del subsistema de plugins"""
        ...

    def get_graphics_settings(self) -> Dict[Any, Any]:
        """Obtiene el diccionario de ajustes graficos y de post-procesado LCD"""
        ...

    def set_graphics_settings(self, scaling_mode: Optional[int] = None, palette_theme: Optional[int] = None, lcd_ghosting_enabled: Optional[bool] = None, lcd_ghosting_factor: Optional[float] = None, lcd_grid_enabled: Optional[bool] = None, lcd_grid_intensity: Optional[float] = None, show_fps: Optional[bool] = None, crt_scanlines: Optional[bool] = None, crt_scanlines_intensity: Optional[float] = None, ambient_glow_enabled: Optional[bool] = None) -> None:
        """Actualiza selectivamente los ajustes graficos y de post-procesado LCD"""
        ...

    def get_audio_settings(self) -> Dict[Any, Any]:
        """Obtiene el diccionario de ajustes del mezclador de audio y atenuacion asistiva"""
        ...

    def set_audio_settings(self, master_volume: Optional[float] = None, master_muted: Optional[bool] = None, ducking_volume: Optional[float] = None, ducking_active: Optional[bool] = None) -> None:
        """Actualiza selectivamente los ajustes principales de volumen y atenuacion de audio"""
        ...

settings: _Settings

class _System:
    """Control general de emulación, velocidad, pausas, reinicios y ciclo de vida."""
    def version(self) -> str:
        """Devuelve la versión actual del motor VisEmu"""
        ...

    def pause(self) -> None:
        """Pausa la emulacion"""
        ...

    def resume(self) -> None:
        """Reanuda la emulacion"""
        ...

    def toggle_pause(self) -> None:
        """Alterna el estado de pausa de la emulacion"""
        ...

    def reset(self) -> None:
        """Reinicia el emulador y el juego actual"""
        ...

    def load_rom(self, filepath: str) -> None:
        """Solicita cargar una ROM desde la ruta de archivo especificada"""
        ...

    def get_speed(self) -> float:
        """Obtiene el multiplicador de velocidad de emulacion actual"""
        ...

    def set_speed(self, speed: float) -> None:
        """Modifica la velocidad de emulacion (0.25x a 4.0x)"""
        ...

    def on_frame(self, callback: Callable[[], None]) -> int:
        """Registra una funcion Python para ser ejecutada por imagen recibida en el hilo de plugins (30 Hz por defecto, devuelve un token)"""
        ...

    def log(self, message: str, level: str = "INFO") -> None:
        """Envia un mensaje a la consola de plugins de la interfaz de VisEmu"""
        ...

    def clear_logs(self) -> None:
        """Limpia los mensajes de la consola de la interfaz"""
        ...

    def get_logs(self) -> List[Any]:
        """Devuelve la lista de mensajes registrados en la consola de plugins"""
        ...

    def is_script_running(self) -> bool:
        """Indica si hay un script de Python en ejecucion en el hilo worker"""
        ...

    def get_current_script(self) -> str:
        """Devuelve el nombre o ruta del script de Python activo"""
        ...

    def save_state(self, slot: int = 0) -> bool:
        """Guarda un estado en disco en la ranura del juego (0 a 9)"""
        ...

    def load_state(self, slot: int = 0) -> bool:
        """Carga el estado desde la ranura en disco del juego (0 a 9)"""
        ...

    def save_state_to_file(self, filepath: str) -> bool:
        """Guarda el estado de la emulacion en un archivo en disco"""
        ...

    def load_state_from_file(self, filepath: str) -> bool:
        """Carga el estado de la emulacion desde un archivo en disco"""
        ...

    def rewind(self, steps: int = 1) -> None:
        """Rebobina la emulacion en N pasos temporales"""
        ...

    def save_state_bytes(self) -> bytes:
        """Guarda y devuelve el estado completo de emulacion serializado en memoria como bytes"""
        ...

    def load_state_bytes(self, data: bytes) -> bool:
        """Carga un estado completo de emulacion desde bytes en memoria"""
        ...

    def is_paused(self) -> bool:
        """Indica si el emulador esta en pausa"""
        ...

    def get_rewind_count(self) -> int:
        """Obtiene el numero de instantaneas de rebobinado disponibles en memoria"""
        ...

    def unregister_on_frame(self, token: int) -> bool:
        """Desregistra un callback de fotograma por su token ID"""
        ...

    def clear_frame_callbacks(self) -> None:
        """Elimina todos los callbacks de fotograma registrados"""
        ...

    def on_start(self, callback: Callable[[], None]) -> int:
        """Registra un callback invocado al iniciar o reiniciar la emulacion (devuelve token ID)"""
        ...

    def unregister_on_start(self, token: int) -> bool:
        """Desregistra un callback de inicio por su token ID"""
        ...

    def clear_start_callbacks(self) -> None:
        """Elimina todos los callbacks de inicio/reinicio registrados"""
        ...

    def on_scanline(self, scanline: int, callback: Callable[[int], None]) -> int:
        """Registra un hook por linea de escaneo (devuelve token ID)"""
        ...

    def unregister_on_scanline(self, token: int) -> bool:
        """Desregistra un hook de scanline por su token ID"""
        ...

    def clear_scanline_callbacks(self) -> None:
        """Elimina todos los callbacks de scanline registrados"""
        ...

    def send_serial_byte(self, byte: int) -> None:
        """Inyecta un byte en el bus de comunicacion Serial/Link Cable"""
        ...

    def on_serial(self, callback: Callable[[int], None]) -> int:
        """Registra un callback invocado al transmitirse un byte por Serial Link Cable (devuelve token ID)"""
        ...

    def unregister_on_serial(self, token: int) -> bool:
        """Desregistra un hook de serial por su token ID"""
        ...

    def clear_serial_callbacks(self) -> None:
        """Elimina todos los callbacks de comunicacion serial registrados"""
        ...

    def clear_all_callbacks(self) -> None:
        """Elimina todos los callbacks registrados (fotograma, inicio, scanline y serial)"""
        ...

    def get_serial_registers(self) -> Dict[Any, Any]:
        """Obtiene los registros de hardware del bus Serial Link Cable ($FF01 SB y $FF02 SC)"""
        ...

    def set_serial_registers(self, sb: Optional[int] = None, sc: Optional[int] = None) -> None:
        """Escribe en los registros de hardware del bus Serial Link Cable ($FF01 SB y/o $FF02 SC)"""
        ...

    def get_emulation_settings(self) -> Dict[Any, Any]:
        """Obtiene los parametros actuales de configuracion de emulacion"""
        ...

    def set_emulation_settings(self, speed_multiplier: Optional[float] = None, pause_on_focus_loss: Optional[bool] = None, boot_clean_room: Optional[bool] = None) -> None:
        """Actualiza selectivamente los parametros de configuracion de emulacion"""
        ...

system: _System

class _Timer:
    """Lectura y control de temporizadores de hardware (DIV, TIMA, TMA, TAC)."""
    def get_timer_state(self) -> Dict[Any, Any]:
        """Devuelve el estado de los registros del temporizador de hardware ($FF04-$FF07)"""
        ...

    def set_timer_state(self, div: Optional[int] = None, tima: Optional[int] = None, tma: Optional[int] = None, tac: Optional[int] = None) -> None:
        """Modifica los registros del temporizador de hardware"""
        ...

    def set_timer_counter(self, tima: int) -> None:
        """Modifica el valor actual del contador del temporizador TIMA ($FF05)"""
        ...

    def set_timer_modulo(self, tma: int) -> None:
        """Modifica el valor de recarga del temporizador TMA ($FF06)"""
        ...

    def set_timer_control(self, tac: int) -> None:
        """Modifica el registro de control del temporizador TAC ($FF07)"""
        ...

    def reset_divider(self) -> None:
        """Reinicia el registro divisor DIV ($FF04) a cero"""
        ...

    def get_div(self) -> int:
        """Obtiene el registro divisor DIV ($FF04)"""
        ...

    def get_tima(self) -> int:
        """Obtiene el contador del temporizador TIMA ($FF05)"""
        ...

    def get_tma(self) -> int:
        """Obtiene el registro de recarga del temporizador TMA ($FF06)"""
        ...

    def get_tac(self) -> int:
        """Obtiene el registro de control del temporizador TAC ($FF07)"""
        ...

    def is_timer_enabled(self) -> bool:
        """Comprueba si el temporizador de hardware TIMA está habilitado (bit 2 de TAC)"""
        ...

    def set_timer_enabled(self, enabled: bool) -> None:
        """Habilita o deshabilita el temporizador de hardware TIMA preservando su frecuencia"""
        ...

    def get_clock_frequency(self) -> int:
        """Devuelve la frecuencia actual del reloj del temporizador en Hz (4096, 16384, 65536 o 262144)"""
        ...

    def set_clock_frequency(self, freq_hz: int) -> None:
        """Configura la frecuencia del reloj del temporizador en Hz (4096, 16384, 65536, 262144)"""
        ...

    def get_cycles_per_tick(self) -> int:
        """Devuelve el numero de T-cycles de CPU necesarios para incrementar TIMA en 1 segun TAC ($FF07)"""
        ...

    def get_ticks_to_overflow(self) -> int:
        """Devuelve cuantos incrementos de TIMA restan hasta el proximo desbordamiento e interrupcion Timer"""
        ...

    def get_cycles_to_overflow(self) -> int:
        """Calcula el numero de T-cycles de CPU restantes hasta que TIMA desborde con la frecuencia actual"""
        ...

    def get_overflow_period_ms(self) -> float:
        """Calcula el periodo exacto en milisegundos entre desbordamientos de TIMA segun TMA ($FF06) y TAC ($FF07)"""
        ...

timer: _Timer

class _Ui:
    """Notificaciones emergentes (toasts), barra de estado y cambio de temas visuales."""
    def set_status_message(self, message: str) -> None:
        """Establece un mensaje temporal en la barra de estado de la ventana principal"""
        ...

    def get_status_message(self) -> str:
        """Obtiene el mensaje actual de la barra de estado de la ventana principal"""
        ...

    def toast(self, message: str, title: str = "VisEmu", icon: str = "[Py]", duration: float = 3.5, r: int = 0, g: int = 230, b: int = 120) -> None:
        """Muestra una notificacion flotante animada (Toast) en la interfaz"""
        ...

    def notify(self, title: str, message: str) -> None:
        """Muestra un aviso rapido en pantalla"""
        ...

    def set_theme(self, theme_name: str) -> bool:
        """Cambia el tema estetico de la interfaz ('classic', 'dark', 'pocket', 'atomic')"""
        ...

    def set_window_title(self, title: str) -> None:
        """Personaliza el titulo de la ventana del emulador"""
        ...

    def set_show_fps(self, enabled: bool) -> None:
        """Muestra u oculta el indicador de fotogramas por segundo (FPS) en pantalla"""
        ...

    def get_show_fps(self) -> bool:
        """Indica si el contador de FPS en pantalla esta activo"""
        ...

    def set_vision_overlay_visible(self, visible: bool) -> None:
        """Activa o desactiva la visibilidad global de la capa de superposicion visual (HUD / IA)"""
        ...

    def is_vision_overlay_visible(self) -> bool:
        """Indica si la capa de superposicion visual (HUD / IA) esta visible"""
        ...

    def clear_status_message(self) -> None:
        """Limpia el mensaje actual de la barra de estado de la ventana principal"""
        ...

    def toast_success(self, message: str, title: str = "Exito", duration: float = 3.5) -> None:
        """Muestra una notificacion Toast de exito con estilo verde"""
        ...

    def toast_warning(self, message: str, title: str = "Aviso", duration: float = 4.0) -> None:
        """Muestra una notificacion Toast de advertencia con estilo ambar"""
        ...

    def toast_error(self, message: str, title: str = "Error", duration: float = 5.0) -> None:
        """Muestra una notificacion Toast de error critico con estilo rojo"""
        ...

ui: _Ui

class _Video:
    """Capturas independientes en NumPy, paletas y efectos de pantalla."""
    def get_framebuffer(self) -> np.ndarray:
        """Obtiene una captura (snapshot seguro e independiente) del framebuffer de 160x144 RGBA como un array de NumPy con propiedad de memoria"""
        ...

    def set_palette(self, theme_name: str) -> bool:
        """Establece la paleta o preset visual ('green', 'pocket', 'contrast', 'night', 'light', 'cyberpunk', 'sunset', 'matrix', 'gbc', 'synthwave')"""
        ...

    def set_custom_palette(self, c0: int, c1: int, c2: int, c3: int) -> None:
        """Establece una paleta con 4 colores RGBA totalmente personalizados"""
        ...

    def set_lcd_ghosting(self, enabled: bool, factor: float = 0.35) -> None:
        """Configura la persistencia física (ghosting) del LCD DMG"""
        ...

    def set_lcd_grid(self, enabled: bool, intensity: float = 0.15) -> None:
        """Configura la rejilla de subpíxeles / scanlines DMG"""
        ...

    def save_screenshot(self, filepath: str = "screenshot.bmp") -> bool:
        """Guarda una captura de pantalla del framebuffer en formato BMP"""
        ...

    def get_palettes(self) -> Dict[Any, Any]:
        """Devuelve un diccionario con todas las paletas prediseñadas disponibles"""
        ...

    def set_scaling_mode(self, mode: str) -> bool:
        """Configura el modo de escalado ('aspect', '1x', '2x', '3x', '4x', 'stretch')"""
        ...

    def get_scaling_mode(self) -> str:
        """Devuelve el modo de escalado de video actual"""
        ...

    def set_screen_shake(self, intensity: float = 5.0, duration: float = 0.3) -> None:
        """Aplica un efecto de temblor de pantalla (Screen Shake)"""
        ...

    def set_crt_scanlines(self, enabled: bool, intensity: float = 0.25) -> None:
        """Activa o desactiva lineas de escaneo CRT simuladas"""
        ...

    def set_camera_offset(self, dx: float, dy: float) -> None:
        """Desplaza la posicion del viewport de la pantalla de juego"""
        ...

    def set_camera_zoom(self, zoom: float = 1.0) -> None:
        """Ajusta el zoom de la pantalla de juego"""
        ...

    def override_framebuffer(self, array: np.ndarray) -> bool:
        """Sobrescribe la pantalla directamente con un array NumPy (144, 160, 4) uint8"""
        ...

    def clear_framebuffer_override(self) -> None:
        """Restaura la salida de video nativa del nucleo emulador"""
        ...

    def has_framebuffer_override(self) -> bool:
        """Indica si la pantalla esta actualmente modificada por un script Python"""
        ...

    def get_pixel(self, x: int, y: int) -> Tuple[Any, ...]:
        """Obtiene el color (R, G, B, A) de un pixel especifico"""
        ...

    def set_pixel(self, x: int, y: int, r: int, g: int, b: int, a: int = 255) -> None:
        """Modifica el color de un pixel"""
        ...

    def apply_fx(self, filter_name: str) -> None:
        """Aplica un filtro preconfigurado ('crt', 'sepia', 'grayscale', 'invert', 'nightvision', 'cyberpunk', 'clear')"""
        ...

    def get_palette_colors(self) -> List[Any]:
        """Devuelve una lista con los 4 colores RGB activos en la paleta"""
        ...

    def create_palette(self, name: str, c0: int, c1: int, c2: int, c3: int) -> None:
        """Crea y aplica una nueva paleta personalizada de 4 colores"""
        ...

    def set_scanline_palette(self, scanline: int, c0: int, c1: int, c2: int, c3: int) -> None:
        """Configura una paleta de 4 colores ARGB exclusiva para una linea de escaneo (0..143)"""
        ...

    def set_scanline_gradient(self, start_y: int, end_y: int, r0: int, g0: int, b0: int, r1: int, g1: int, b1: int) -> None:
        """Genera un degradado de color vertical raster a lo largo de un rango de scanlines"""
        ...

    def clear_scanline_palettes(self) -> None:
        """Restaura la paleta uniforme eliminando efectos copper por scanline"""
        ...

    def set_scanline_scroll_x(self, scanline: int, offset: int) -> None:
        """Desplaza horizontalmente una scanline (efecto de ondas de agua / calor)"""
        ...

    def clear_scanline_scroll(self) -> None:
        """Elimina la distorsion de scroll horizontal por scanlines"""
        ...

    def screen_flash(self, r: int = 255, g: int = 255, b: int = 255, a: int = 180, frames: int = 10) -> None:
        """Produce un destello de color con desvanecimiento sobre la pantalla"""
        ...

    def set_color_tint(self, r: int, g: int, b: int, a: int = 128) -> None:
        """Aplica un tinte de color translúcido de post-procesado a la pantalla (RGBA)"""
        ...

    def get_color_tint(self) -> Dict[Any, Any]:
        """Devuelve los parámetros del tinte de color de post-procesado actual"""
        ...

    def clear_color_tint(self) -> None:
        """Elimina el tinte de color de post-procesado"""
        ...

    def get_crt_scanlines(self) -> Dict[Any, Any]:
        """Devuelve el estado e intensidad de las líneas de escaneo CRT"""
        ...

    def get_lcd_ghosting(self) -> Dict[Any, Any]:
        """Devuelve el estado de simulación de persistencia LCD DMG"""
        ...

    def get_lcd_grid(self) -> Dict[Any, Any]:
        """Devuelve el estado de la rejilla de píxeles DMG"""
        ...

    def get_camera(self) -> Dict[Any, Any]:
        """Devuelve el zoom y desplazamiento actuales de la cámara"""
        ...

    def set_ambient_glow(self, enabled: bool) -> None:
        """Activa o desactiva el resplandor ambiental suave Ambilight alrededor de la pantalla"""
        ...

    def get_ambient_glow(self) -> bool:
        """Comprueba si el resplandor Ambilight esta activo"""
        ...

    def get_frame_luminance(self) -> float:
        """Calcula la luminancia perceptual media (0.0 a 255.0) del framebuffer actual de 160x144"""
        ...

    def reset_camera(self) -> None:
        """Restablece el zoom (1.0x) y desplazamiento (0, 0) de la camara de juego"""
        ...

video: _Video
