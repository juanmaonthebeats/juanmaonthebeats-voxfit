# JMB VoxFit

**Beat-aware vocal shaper** — tu voz adaptada automáticamente al contexto del beat.

Parte del ecosistema **JMB Audio Labs** by [Juanma On The Beats](https://juanmaonthebeats.com.ar).

---

## ¿Qué hace?

VoxFit es el primer plugin de voz **que escucha el beat** y adapta el procesamiento de la voz en tiempo real para que ambas señales convivan sin pisarse.

- **Sidechain input** del beat
- **Análisis espectral** en tiempo real de voz y beat
- **EQ dinámico inteligente** que abre espacio en la voz justo donde el beat tiene energía
- **Modos por género** (Urbano, Pop, Hip-Hop) con curvas optimizadas por el ingeniero
- **1 knob macro "Fit Amount"** para controlar la intensidad total
- **Medidor de collision** que muestra qué tanto se están pisando voz y beat

Pensado para **artistas emergentes que se graban solos** y no saben mezclar la voz contra el instrumental.

---

## Compatibilidad

| Plataforma | Formato | Arquitectura |
|---|---|---|
| **Windows 10/11** | VST3 | x64 |
| **macOS 10.13+** | VST3 | Universal (Intel + Apple Silicon) |

Validado automáticamente con **Pluginval Nivel 8** en cada build.

---

## Compilación

El plugin se compila automáticamente en GitHub Actions cuando hay un push a `main`.

Los artefactos (`.vst3` comprimidos) quedan disponibles en la pestaña **Actions** → **último workflow exitoso** → **Artifacts**.

### Compilar localmente (opcional)

**Requisitos**:
- CMake 3.22+
- Compilador C++17 (MSVC en Windows, Xcode en macOS)

```bash
cmake -B build -S .
cmake --build build --config Release
```

El bundle `.vst3` resultante queda en `build/JMB_VoxFit_artefacts/Release/VST3/`.

---

## Instalación del VST3

### Windows
Copiar `JMB VoxFit.vst3` a:
```
C:\Program Files\Common Files\VST3\
```

### macOS
Copiar `JMB VoxFit.vst3` a:
```
/Library/Audio/Plug-Ins/VST3/
```

Reabrir tu DAW y rescanear plugins.

---

## Licencia

Software propietario. © Juanma On The Beats, 2026.
