# Chiptune Synth – Etapa 1: Oscillator Engine

Motor de osciladores chiptune escrito en C11 estándar con interfaz de consola para generar y exportar señales de audio en formato WAV PCM de 16 bits mono.

> **Estado del proyecto:** Etapa 1 (Oscillator Engine). Esta versión se enfoca exclusivamente en la síntesis básica de formas de onda y su prueba desde terminal, dejando la arquitectura preparada para incorporar futuras etapas (CLAP, MIDI, envolventes, polifonía y efectos).

---

## Arquitectura de archivos

```text
chiptune-synth/
│
├── src/
│   ├── main.c          # Interfaz interactiva de consola y exportador WAV PCM 16-bit mono
│   ├── oscillator.c    # Implementación matemática de los osciladores y acumulador de fase
│   ├── envelope.c      # Generador de envolvente ADSR (Attack, Decay, Sustain, Release)
│   ├── voice.c         # Gestión individual de voz (oscilador + envolvente + nota MIDI)
│   ├── synth.c         # Motor polifónico: administración de voces, mezcla y volumen general
│   ├── effects.c       # Cadena de efectos post-mezcla (Chorus, Delay, Reverb)
│   ├── midi.c          # Recepción y decodificación de eventos MIDI / CLAP Note
│   └── clap_plugin.c   # Plugin CLAP (entry, factory, audio/note ports, params, process)
│
├── include/
│   ├── oscillator.h    # Tipos, estructura Oscillator y API pública del motor de oscilación
│   ├── envelope.h      # Tipos, estructura Envelope y API ADSR
│   ├── voice.h         # Estructura Voice y conversión MIDI a frecuencia
│   ├── synth.h         # Estructura Synth y API del sintetizador polifónico
│   ├── effects.h       # Estructura EffectsChain y API de efectos
│   └── midi.h          # API de procesamiento de eventos MIDI y CLAP
│
├── external/
│   └── clap/           # Cabeceras oficiales de CLAP (free-audio/clap)
│
├── output/             # Carpeta donde se guardan los archivos WAV generados
│
├── CMakeLists.txt      # Configuración de compilación con CMake (C11)
└── README.md           # Documentación del proyecto
```

---

## Osciladores implementados

Todos los osciladores periódicos utilizan un acumulador de fase normalizado en el intervalo $[0, 1)$ que avanza según:

$$\text{phase\_increment} = \frac{\text{frequency}}{\text{sample\_rate}}$$

La fase se conserva entre llamadas sucesivas a `oscillator_next_sample` y `oscillator_process_block` para garantizar continuidad sin discontinuidades entre bloques.

- **Square Wave (`OSC_WAVE_SQUARE`):** Onda cuadrada simétrica (ciclo de trabajo fijo del 50%). Alterna entre $+1.0$ y $-1.0$.
- **Pulse Wave (`OSC_WAVE_PULSE`):** Onda rectangular con ancho de pulso (*duty cycle*) configurable entre `0.01` y `0.99` (valor predeterminado `0.50`).
- **Triangle Wave (`OSC_WAVE_TRIANGLE`):** Onda triangular lineal entre $-1.0$ y $+1.0$.
- **Saw Wave (`OSC_WAVE_SAW`):** Onda diente de sierra ascendente de $-1.0$ a $+1.0$.
- **Noise (`OSC_WAVE_NOISE`):** Ruido blanco pseudoaleatorio generado mediante un PRNG determinista (*Xorshift32*) con estado interno encapsulado en cada instancia de `Oscillator`, reproducible para una misma semilla.

---

## Cómo compilar

### Con CMake (recomendado)

Desde la raíz del repositorio:

```bash
cmake -S . -B build
cmake --build build
```

El ejecutable se generará dentro de la carpeta `build/` (en Windows puede quedar en `build/chiptune_synth.exe` o `build/Debug/chiptune_synth.exe` según el generador).

### Compilación manual alternativa con GCC

CLI:
```bash
gcc -std=c11 -Wall -Wextra -Wpedantic -Iinclude src/main.c src/oscillator.c src/envelope.c src/voice.c src/synth.c src/effects.c -o build/chiptune_synth.exe -lm
```

Plugin CLAP:
```bash
gcc -std=c11 -Wall -Wextra -Wpedantic -shared -static-libgcc -Iinclude -Iexternal/clap/include src/clap_plugin.c src/midi.c src/synth.c src/voice.c src/envelope.c src/oscillator.c src/effects.c -o build/chiptune_synth.clap -lm
```

---

## Cómo ejecutar

Ejecutar el binario desde la **raíz del proyecto** para que la ruta relativa `output/` apunte correctamente a la carpeta de salida:

En Windows (PowerShell / CMD):

```powershell
.\build\chiptune_synth.exe
```

En Linux / macOS:

```bash
./build/chiptune_synth
```

---

## Uso del menú y configuración

Al iniciar el programa se mostrará el menú principal:

```text
================================
       CHIPTUNE SYNTH v0.1
================================

Seleccione una forma de onda:

[1] Square Wave
[2] Pulse Wave
[3] Triangle Wave
[4] Saw Wave
[5] Noise

[0] Salir

Opcion:
```

1. Ingrese un número del `1` al `5` para elegir la forma de onda (o `0` para salir).
2. Configure los parámetros solicitados (puede presionar **Enter** en cualquier campo para aceptar el valor predeterminado mostrado entre corchetes):
   - **Frecuencia de muestreo (Hz):** entre `8000` y `192000` (predeterminado: `44100`).
   - **Frecuencia (Hz):** mayor que `0` y hasta `sample_rate / 2` (predeterminado: `440`).
   - **Amplitud:** normalizada entre `0.0` y `1.0` (predeterminado: `0.8`).
   - **Duración (segundos):** entre `0.01` y `3600` (predeterminado: `3.0`).
   - **Ancho de pulso / Duty cycle:** solicitado únicamente para *Pulse Wave*, entre `0.01` y `0.99` (predeterminado: `0.50`).
3. El programa generará el archivo WAV y mostrará su ruta en consola antes de volver al menú principal.

---

## Dónde se guardan los archivos WAV

Todos los archivos generados se almacenan en la carpeta `output/` en formato **WAV PCM de 16 bits, mono**, con nombres descriptivos como:

- `output/01_square_440Hz.wav`
- `output/02_pulse_440Hz_dc25.wav`
- `output/03_triangle_440Hz.wav`
- `output/04_saw_440Hz.wav`
- `output/05_noise.wav`
