# MASTERING FELINO 1.0

Plugin VST3 de masterización (C++17, JUCE 8.0.6).

## Obtener el VST3 para Windows 11
**Opción A, sin instalar nada (GitHub):** crea un repositorio, sube el contenido de esta carpeta
(incluida `.github`), abre *Actions → VST3 Windows x64 → Run workflow* y descarga el artefacto.

**Opción B, en tu PC:** instala Visual Studio 2022 Community ("Desarrollo para el escritorio con C++",
que incluye CMake) y Git. Abre "Developer Command Prompt for VS 2022" en esta carpeta y ejecuta
`BUILD_WINDOWS.bat`. JUCE se descarga solo.

## Instalación
Copia la carpeta completa `MASTERING FELINO.vst3` en `C:\Program Files\Common Files\VST3`
(pide permisos de administrador).

## Cubase
Abre *Studio → VST Plug-in Manager* y pulsa *Rescan*. Inserta MASTERING FELINO como último
inserto del canal Stereo Out (o en Control Room solo si no quieres que se exporte).

## FL Studio
*Options → Manage plugins → Find installed plugins*. Márcalo como favorito y cárgalo en el
último slot del canal **Master** del Mixer. Comprueba que no haya ganancia después.

## Uso
| Acción | Cómo |
|---|---|
| Restablecer una perilla | Doble clic |
| Guardar / restaurar originales / reiniciar LUFS | Botón del disquete |
| Cambiar lectura (Peak, RMS, LUFS M/S/I, True Peak) | Clic en la casilla PEAK |
| Compresor multibanda | Clic derecho en COMPRESSOR (aparece "MB") |
| Tamaño de la ventana | Arrastrar la esquina (760 a 1536 px de ancho) |

El botón Custom recupera tu último preset guardado. Un `*` indica que el preset fue modificado.
Presets de usuario: `%APPDATA%\MasteringFelino\Presets`.

## Cadena DSP
Low Cut y High Cut (12 dB/oct) → brillo (shelf 7 kHz, ±6 dB) → compresor (banda ancha o 3 bandas,
200 Hz / 3 kHz) → anchura M/S (graves sin ensanchar) → Output → limitador con anticipación y
detección True Peak x4. Output va antes del limitador, así el techo se respeta siempre.
Stereo Width: 50 % = sin cambios. EQ Brightness: 50 % = plano. Cálculo interno en 64 bits.

## Estructura
`Source/MasteringEngine.h` (DSP y medición), `Source/Presets.h` (valores de fábrica),
`Source/PluginProcessor.*` (parámetros, estado, presets), `Source/PluginEditor.*` (interfaz),
`Tests/` (pruebas), `tools/prepare_background.py` (genera el fondo desde la referencia).

## Licencias
Antes de distribuir o vender, revisa la licencia de JUCE (AGPLv3 o comercial).
