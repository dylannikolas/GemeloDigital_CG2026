# Verificación y sustentación del gemelo digital

## Guion de prueba

Ejecuta desde la raíz del repositorio, en la terminal de Windows con CMake y MinGW en el PATH.

    cmake --build build -j 4
    .\build\GemeloDigital.exe --self-test
    .\build\GemeloDigital.exe --smoke-render
    .\build\GemeloDigital.exe --export-all-scenarios --metrics-dir=metrics/mejorado
    .\build\GemeloDigital.exe

1. **Rutas:** en «Escenarios», observa las rutas desde el Laboratorio A. Bloquea la puerta este y comprueba que queda la oeste. Bloquea ambas y comprueba que el laboratorio queda sin ruta. La salida compartida es la mampara y la escalera. Verifica in situ que las dos puertas modeladas corresponden al edificio real antes de presentarlas como evidencia.
2. **Emergencia:** elige otro nodo en «Ubicación del incendio», inicia el incendio y compara la ruta y el estado de los agentes. Cambia un bloqueo, visualiza el grafo y exporta las rutas planificadas.
3. **Pipeline:** selecciona una superficie con clic derecho; abre «Matrices M, V, P y viewport». Activa las tangentes. Para distinguir los planos de recorte desde fuera, congela el frustum y cambia a otra cámara. Los modos T/R/S dibujan el gizmo en escena; las transformaciones se editan en el panel.
4. **Avatar:** activa «Rig y labios en malla OBJ (experimental)». Prueba las dos mallas con los controles manuales: elige una articulación y cambia sus rotaciones. Compara con la vista esquelética. El rig usa 23 articulaciones jerárquicas y hasta cuatro pesos por vértice. Los pesos y la máscara facial se estiman automáticamente y necesitan ajuste y revisión visual en ambos escaneos.
5. **Voz:** inicia el servicio en otra terminal. Si solo quieres probar texto + TTS, SpeechRecognition/PyAudio no son necesarios. Windows requiere una voz SAPI española; SAPI_VOICE permite elegirla. Los visemas usan marcas a 16 kHz, con siete agrupaciones visibles. Compara con y sin sincronización y prueba repetir y detener el audio.

    python python_service/server.py

Prueba escrita: «Dime tu posición y estado actual». Para voz, instala las dependencias en un entorno virtual propio, conecta un micrófono y usa el botón que anuncia Google STT. El flujo de voz puede fallar si no hay red, permisos o dispositivo; los botones del motor no dependen del servidor. «Ignorar turno» impide que una transcripción pendiente ejecute acciones, pero no cancela una petición que ya haya salido hacia Google. «Detener audio» para la reproducción local.

El intérprete opcional usa la [API local de Ollama](https://docs.ollama.com/api/chat). Déjalo desactivado si no hay un modelo instalado. La transcripción y el estado se envían a 127.0.0.1:11434. Configura un modelo local, no uno en la nube. La respuesta es una lista de acciones validadas; el texto final, las rutas y las métricas los calcula el simulador.

## Pruebas reproducibles

    python -B python_service/eval_stt_matrix.py
    python -B -m unittest discover -s python_service -p test_voice.py -v

La matriz de frases es una prueba del clasificador, **no una evaluación del micrófono**. Los CSV de simulación contienen métricas por agente y rutas planificadas; no son cotas de evacuación reales. La simulación académica simplifica el movimiento, el humo y el comportamiento humano.

## Evidencia que el equipo debe levantar

- Bitácora con fecha, medidas propias, fotografías autorizadas y comprobación de las dos puertas. Si se exigen dos salidas independientes, consultar al docente: aquí se modela una única salida oficial.
- Procedencia de los dos avatares, consentimientos, limpieza, retopología, UV, rig y validación visual por integrante. No incluir capturas biométricas crudas si no es necesario.
- Prueba STT con tres voluntarios, ruido diferenciado y consentimiento: intención esperada y observada, rechazos correctos, tiempo desde fin de habla hasta acción y un informe de errores. Para TTS, medir el desfase en un registro audiovisual real; las marcas internas no miden la latencia física de altavoz/pantalla.
- Informe técnico final, rendimiento medido, video y defensa; documentar contribuciones e IA. El asistente ayudó a implementar y verificar cambios de código en navegación, pipeline, rig, TTS, y pruebas. Cada integrante debe registrar su participación real.
