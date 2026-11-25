# Voiced — by Nazari Software

Plugin VST3 que realza dinámicamente el brillo y el "aire" de las voces. Da presencia y brillo sin volverse áspero: cuando la voz ya tiene muchos agudos (sibilancias como "s", "t", "ch"), Voiced suma automáticamente menos.

![Voiced](Resources/screenshot.png)

## Controles

| Control | Qué hace |
|---|---|
| **Mid Air** | Presencia e inteligibilidad (≈ 3–8 kHz). Hasta ≈ +6.5 dB más armónicos suaves |
| **High Air** | Brillo y "aire" (≈ 10 kHz hacia arriba). Hasta ≈ +8.5 dB más armónicos suaves |
| **Trim** | Ganancia de salida (−18 a +6 dB) para comparar a igual volumen |
| **OUT** | Medidor de pico de salida (la zona roja es por encima de 0 dB) |

El halo detrás de cada perilla se ilumina según cuánto está sumando esa banda en ese momento.
Doble clic en una perilla la vuelve a su valor por defecto.

## Cómo funciona

Cada banda suma a la señal original:
1. **Realce tipo shelf**: un shelf de agudos fijo, mezclado según la perilla. No resta en ninguna frecuencia.
2. **Excitador**: genera armónicos pares suaves (rectificación) a partir de una banda un poco más grave y deja pasar solo lo que cae por encima de la banda. Es proporcional a la señal, así que no depende del volumen de entrada ni se dispara en los ataques.
3. **Control dinámico**: compara la energía de la banda con la de la señal completa. Si la banda domina (sibilancia, platillos), reduce el realce.

Todo se procesa con sobremuestreo 4x para que los armónicos no produzcan aliasing. Latencia: 6 muestras (se informa al DAW).

### Tips
- Con poco se logra mucho: 10–40 % suele bastar.
- Ponlo **después** del de-esser y del compresor.
- También sirve en buses de voces, coros, guitarras acústicas y overheads.

## Compilar

Requisitos: CMake 3.22+ y un compilador C++17.
- **Windows:** Visual Studio 2022 (con "Desarrollo de escritorio con C++")
- **macOS:** Xcode / Command Line Tools
- **Linux:** g++ y las librerías de desarrollo de ALSA, X11 y FreeType

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

La primera vez CMake descarga JUCE automáticamente. El plugin queda en:
`build/Voiced_artefacts/Release/VST3/Voiced.vst3`

### Compilar automáticamente en GitHub
Sube esta carpeta a un repositorio de GitHub. El workflow en `.github/workflows/build.yml` compila Voiced para **Windows, macOS y Linux** en cada push. Los `.vst3` se descargan desde **Actions → (la ejecución) → Artifacts**.

## Instalar

Copia la carpeta `Voiced.vst3` a:
- **Windows:** `C:\Program Files\Common Files\VST3\`
- **macOS:** `/Library/Audio/Plug-Ins/VST3/` (si macOS lo bloquea: `xattr -dr com.apple.quarantine /Library/Audio/Plug-Ins/VST3/Voiced.vst3`)
- **Linux:** `~/.vst3/`

Después vuelve a escanear los plugins en tu DAW. Aparece como **Voiced** del fabricante **Nazari Software**.

## Personalizar
- Logo: `Resources/logo.png`
- Frecuencias, ganancia máxima y sensibilidad dinámica de cada banda: constructor de `VoicedAudioProcessor` en `Source/PluginProcessor.cpp`
- Interfaz: `Source/PluginEditor.cpp`
- Versión, nombre y fabricante: `CMakeLists.txt`
