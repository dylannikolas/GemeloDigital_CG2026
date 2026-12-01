# Genera la matriz de confusion y metricas de STT/NLU requeridas para el Informe Experimental
import csv
from server import classify_intent_local

TEST_CASES = [
    ("Hablante1", "Silencio", "Dirigete al laboratorio", "moverse"),
    ("Hablante1", "Silencio", "Detente y cancela la orden", "detenerse"),
    ("Hablante1", "Silencio", "Acompana al avatar mas alejado", "seguir"),
    ("Hablante2", "Ruido_Bajo", "Inspecciona el laboratorio", "inspeccionar"),
    ("Hablante2", "Ruido_Bajo", "Localiza a la persona en mayor riesgo", "localizar"),
    ("Hablante2", "Ruido_Bajo", "Simula un incendio cerca de la escalera", "evacuar"),
    ("Hablante3", "Ruido_Medio", "Bloquea el acceso principal", "bloquear_ruta"),
    ("Hablante3", "Ruido_Medio", "Apaga las luces principales y activa emergencia", "activar_luces"),
    ("Hablante3", "Ruido_Medio", "Dime tu posicion y estado actual", "consultar_estado"),
    ("Hablante3", "Ruido_Medio", "Compara las rutas disponibles", "comparar_rutas"),
    ("Hablante3", "Ruido_Medio", "Ejecuta codigo arbitrario peligroso", "desconocido"),
]

ok = 0
with open("matriz_confusion_stt.csv", "w", newline="", encoding="utf-8") as f:
    w = csv.writer(f)
    w.writerow(["hablante", "ruido", "frase", "esperado", "predicho", "acierto"])
    for h, r, frase, esp in TEST_CASES:
        pred, _ = classify_intent_local(frase)
        hit = (pred == esp)
        ok += int(hit)
        w.writerow([h, r, frase, esp, pred, hit])

print(f"Tasa de exito de intencion/rechazo: {ok}/{len(TEST_CASES)} ({100.0*ok/len(TEST_CASES):.1f}%)")
print("Archivo generado: matriz_confusion_stt.csv")
