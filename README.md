# Gemelo Digital — 3er Piso de la Escuela de Informática (UNT)

**Gemelo Digital Inteligente** del 3er piso de la Escuela Profesional de Informática de la **Universidad Nacional de Trujillo (UNT)**, desarrollado en **C++17 + OpenGL 3.3 Core + GLSL** para el curso de **Computación Gráfica (2026)**.

El sistema integra reconstrucción arquitectónica 3D texturizada, avatares humanos escaneados con deformación articular en GPU (`3DModel.obj` y `avatar2.obj`), navegación **A\*** con salida única oficial por la **Mampara de Vidrio**, simulación de cuatro escenarios de emergencia (*Normal*, *Incendio en Laboratorio A*, *Sismo* y *Congestión*) con exportación automatizada de métricas en CSV, e interacción multimodal por voz (**STT / NLU / TTS + visemas**) con respaldo completo en modo *offline*.

---

## Autores

- **Dylan Nikolas Jara Solorzano**
- **Zamora Alban Fabricio**

---

## Características principales

- **Renderizado OpenGL 3.3+ Core y GLSL:** Iluminación direccional + luces de emergencia, *Shadow Mapping* (2048×2048 con PCF 3×3), paneles semitransparentes (`GL_BLEND`) para la **Mampara de Vidrio**, efectos de humo/fuego y deformación articular suave (*smoothstep*) en *vertex shader* para los avatares escaneados.
- **Arquitectura fiel con salida única:** Acceso/evacuación oficial del 3er piso exclusivamente por la **Mampara de Vidrio** conectada a la escalera principal hacia el 1er piso; detección automática de agentes `Atrapados` cuando un bloqueo corta la única salida.
- **Simulación de emergencias y métricas reproducibles:**
  - `Normal`: evacuación base de 4 agentes.
  - `Incendio`: foco en **Laboratorio A** con penalización de humo en A\*, desaceleración por baja visibilidad y desvío seguro hacia la mampara.
  - `Sismo`: colapso en **Pasillo Centro** que aísla a los ocupantes del ala oeste.
  - `Congestion`: alta densidad de **12 agentes** convergiendo simultáneamente en el cuello de botella de la Mampara de Vidrio, registrando colisiones (`collisions`) y tiempos de espera (`wait_time_s`).
- **Interacción por voz y panel ImGui:** Microservicio local HTTP en Python (`127.0.0.1:8765`) para transcripción de voz, clasificación de intenciones, síntesis TTS y sincronización labial, además de controles completos desde Dear ImGui (incluyendo selector de personaje activo).

---

## Dependencias

### Motor C++ / OpenGL
- **CMake** ≥ 3.16
- **Compilador C++17** (MinGW64 GCC / MSVC / Clang)
- **OpenGL 3.3+ Core**
- **GLEW** (cargador de extensiones OpenGL utilizado en `CMakeLists.txt`; equivalente en rol a GLAD)
- **GLFW 3.4** *(descargado automáticamente por CMake `FetchContent` si no está instalado)*
- **GLM 1.0.1** *(descargado automáticamente por CMake `FetchContent` si no está instalado)*
- **Dear ImGui v1.91.5** *(descargado automáticamente por CMake `FetchContent`)*
- **stb_image** *(descargado automáticamente por CMake `FetchContent`)*
- **nlohmann/json v3.11.3** *(descargado automáticamente por CMake `FetchContent`)*

### Microservicio de voz (opcional / modo interactivo con micrófono)
- **Python 3.x** (recomendado 3.10–3.12)
- Paquetes declarados en [python_service/requirements.txt](python_service/requirements.txt): `SpeechRecognition`, `pyttsx3`, `python-dotenv`, `PyAudio`.

> **Nota (Windows con MSYS2 MinGW64):** Para instalar las herramientas base y GLEW una sola vez:
> ```bash
> pacman -S --needed mingw-w64-x86_64-gcc mingw-w64-x86_64-cmake mingw-w64-x86_64-ninja mingw-w64-x86_64-glew mingw-w64-x86_64-glfw mingw-w64-x86_64-glm git
> ```

---

## Compilación y ejecución

### 1. Compilar el motor C++
Desde la raíz del repositorio:
```powershell
cmake -B build
cmake --build build
```
*(Si usas MSYS2 MinGW64 con Ninja: `cmake -B build -G Ninja` y `cmake --build build`.)*

### 2. Ejecutar el motor interactivo
```powershell
.\build\GemeloDigital.exe
```
El ejecutable detecta automáticamente la carpeta raíz del proyecto para cargar `assets/models/` y `assets/textures/`.

### 3. Ejecutar el microservicio de voz (STT / NLU / TTS)
En otra terminal, desde la raíz del repositorio:
```powershell
pip install -r python_service/requirements.txt
python python_service/server.py
```
El servidor quedará escuchando en `http://127.0.0.1:8765`. Si el servicio no está iniciado, el motor gráfico continúa funcionando normalmente con los botones y comandos *offline* de ImGui.

#### Privacidad de STT (`recognize_google`) y clasificador NLU determinista (sin LLM)
- **Reconocimiento de voz (STT):** `python_service/server.py` utiliza `SpeechRecognition` con `recognize_google()` (servicio remoto **Google Web Speech API**) **únicamente** cuando el usuario otorga consentimiento explícito presionando el botón **«Hablar por Micrófono»** en ImGui. No existe grabación continua en segundo plano ni retención local de archivos de audio; solo se registran la transcripción textual y las latencias medidas con `time.perf_counter()` en `stt_tts_metrics.csv`. Si no hay micrófono o librería de audio disponible, el servicio responde en modo fallback explícito marcado con `"simulated": true` y el prefijo `[SIMULADO]`.
- **Clasificador de intenciones (NLU sin LLM):** la comprensión de comandos es **100% determinista y local, basada en reglas con expresiones regulares de límites de palabra (`\b`)**, con soporte para comandos compuestos (múltiples acciones por frase) y extracción de ubicación (`Mampara_Vidrio_Salida` / acceso principal, `Laboratorio_A`, `Pasillo_Centro`, etc.). **No utiliza ningún modelo LLM externo ni requiere claves de API (`LLM_API_KEY`).**
- **Verificación del clasificador NLU:**
  ```powershell
  python python_service/eval_stt_matrix.py
  ```

### 4. Reproducir los experimentos y exportar los 4 CSV
Para ejecutar secuencialmente los 4 escenarios en modo *headless* (`dt = 1/60 s`, tope 120 s) y regenerar los archivos en `metrics/`:
```powershell
.\build\GemeloDigital.exe --export-all-scenarios
```

#### Resultados de referencia generados (`metrics/*.csv`)

| Escenario | Archivo | Tiempo (s) | Evacuados | Atrapados | Colisiones | Espera total (s) | Dist. prom. (m) |
| :--- | :--- | ---: | :---: | :---: | ---: | ---: | ---: |
| **Normal** | `metrics/metricas_normal.csv` | 25.02 | 4 / 4 | 0 | 2 | 0.28 | 46.29 |
| **Incendio** | `metrics/metricas_incendio.csv` | 35.62 | 4 / 4 | 0 | 0 | 0.13 | 46.74 |
| **Sismo** | `metrics/metricas_sismo.csv` | 19.63 | 3 / 4 | 1 | 0 | 0.00 | 29.70 |
| **Congestion** | `metrics/metricas_congestion.csv` | 32.72 | 12 / 12 | 0 | 12 | 15.18 | 48.49 |

---

## Controles

### Navegación y cámara
- **`W`, `A`, `S`, `D`** (y **`Q` / `E`** para subir/bajar): desplazamiento en modo Cámara Libre.
- **Ratón (Clic Izquierdo + arrastrar):** rotar cámara.
- **Ratón (Clic Derecho):** *Ray Casting* inverso sobre la escena (selección de objeto, triángulo e inspector geométrico).
- **Tecla `1`:** **Vista General** (Cámara Libre).
- **Tecla `2`:** **Primera Persona** (vista desde la cabeza del avatar seleccionado).
- **Tecla `3`:** **Tercera Persona** (seguimiento detrás del avatar seleccionado).

### Interfaz ImGui
- **Selector de personaje activo:** permite dirigir comandos de voz y acciones rápidas a **`Avatar 1 (Dylan)`**, **`Avatar 2 (Lab A)`** o **`Todos`**.
- **Panel de escenarios y bloqueos:** disparo directo de `Normal`, `Incendio (Laboratorio A)`, `Sismo`, `Congestion`, luces de emergencia y bloqueo dinámico de rutas.
- **Comandos de voz / Offline:** botón de escucha de micrófono y accesos directos para inspeccionar el laboratorio, evacuar, comparar rutas o detener al agente.

---

## Estructura de carpetas

```text
GemeloDigital_CG2026/
├── CMakeLists.txt                  # Configuración de compilación y FetchContent
├── LICENSE                         # Licencia MIT del proyecto
├── .gitignore                      # Exclusiones de compilación, entornos virtuales y backups
├── README.md                       # Documentación principal del proyecto
├── assets/
│   ├── models/                     # Avatares escaneados activos (3DModel.obj, avatar2.obj + .mtl/.jpg)
│   └── textures/                   # Texturas fotográficas del edificio de Informática (UNT)
├── docs/
│   └── GUIA_SUSTENTACION_MATEMATICA.md  # Fundamento matemático del pipeline gráfico y A*
├── metrics/
│   ├── metricas_normal.csv         # Métricas por agente — Escenario Normal
│   ├── metricas_incendio.csv       # Métricas por agente — Escenario Incendio (Lab A)
│   ├── metricas_sismo.csv          # Métricas por agente — Escenario Sismo
│   └── metricas_congestion.csv     # Métricas por agente — Escenario Congestión (12 agentes)
├── python_service/
│   ├── server.py                   # Microservicio HTTP local (STT, NLU, TTS y visemas)
│   ├── eval_stt_matrix.py          # Evaluación de matriz de confusión de intenciones
│   ├── requirements.txt            # Dependencias Python exactas
│   └── .env.example                # Plantilla de variables de entorno (no subir .env)
└── src/
    ├── main.cpp                    # Bucle OpenGL, cámaras (1/2/3), shaders y modo --export-all-scenarios
    ├── animation/                  # Avatar.h/.cpp (carga .obj, animación y estados)
    ├── camera/                     # CameraSystem.h/.cpp (Libre, Primera Persona, Tercera Persona)
    ├── comm/                       # VoiceBridge.h/.cpp (cliente HTTP WinSock + despacho de comandos)
    ├── math/                       # PipelineInspector.h/.cpp (Ray Casting e inspección MVP)
    ├── renderer/                   # Shader.h/.cpp y Shaders.h (GLSL PBR/Blinn-Phong, sombras y skinning)
    ├── scene/                      # Scene.h/.cpp (geometría 3er piso UNT, Mampara de Vidrio y colisiones AABB)
    ├── simulation/                 # Navigation.h/.cpp (grafo A* con penalización de humo) y EmergencySim.h/.cpp
    └── ui/                         # GuiManager.h/.cpp (panel Dear ImGui y selector de personaje)
```

---

## Licencias

- **Código fuente y documentación del proyecto:** Distribuido bajo licencia **MIT** — ver archivo [LICENSE](LICENSE) (Curso de Computación Gráfica, Escuela Profesional de Informática, Universidad Nacional de Trujillo — UNT, 2026).
- **Recursos multimedia propios (`assets/models/`, `assets/textures/`):** Modelos 3D escaneados y fotografías de referencia capturadas por los autores en la Escuela de Informática (UNT) con fines académicos.
- **Librerías de terceros:**
  - **GLFW:** zlib/libpng License
  - **GLEW:** Modified BSD License / MIT License
  - **GLM:** The Happy Bunny License / MIT License
  - **Dear ImGui:** MIT License
  - **stb_image:** MIT License / Public Domain
  - **nlohmann/json:** MIT License
  - **SpeechRecognition:** BSD-3-Clause License
  - **pyttsx3:** Mozilla Public License 2.0 (MPL-2.0)
  - **python-dotenv:** BSD-3-Clause License
  - **PyAudio:** MIT License
