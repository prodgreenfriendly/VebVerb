# VebVerb

Reverb algorítmico VST3 para Windows (64 bits), pensado para FL Studio.

## Instalar
1. Descarga `VebVerb-Windows-x64.zip` desde **Releases**.
2. Descomprime y copia la carpeta `VebVerb.vst3` en `C:\Program Files\Common Files\VST3\`.
3. En FL Studio: *Options > Manage plugins > Find installed plugins*. Aparece como **VebVerb** (efecto).

## Controles
- **Modos:** Room, Chamber, Hall, Cathedral, Plate, Ambience.
- **Pre-delay, Size, Decay, Damping, Diffusion:** forma de la cola.
- **Mix** (100 % si lo usas en un canal de envío), **Early**, **Modulation**, **Low cut**, **High cut**, **Width**.
- **Freeze:** sostiene la cola indefinidamente. **Bypass**.
- **Bass decay / Bass freq:** duración de los graves. **Mod rate**, **Tone**.
- **Shimmer** (octava arriba), **Drive** (saturación), **Ducking / Release**, **Gate** (reverb cortado).
- Doble clic en un control vuelve a su valor inicial.

No incluye convolución (IR), spring ni reverse.

## Presets
**Guardar** y **Cargar** usan archivos `.vebpreset` en `Documentos\VebVerb\Presets`; los de esa carpeta aparecen en el menú.
FL Studio también guarda todos los ajustes dentro del proyecto `.flp`.

## Compilar
`cmake -S . -B build -A x64` y `cmake --build build --config Release` (Visual Studio con C++ y CMake).
GitHub Actions compila, prueba y publica cada cambio en `main`.

## Licencia
Usa [JUCE](https://juce.com), con licencia dual (AGPLv3 o comercial). Revisa sus condiciones antes de distribuir o vender el plugin.
