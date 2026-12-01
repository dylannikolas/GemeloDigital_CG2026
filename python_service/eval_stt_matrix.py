# Evalúa el clasificador determinista NLU (regex \b, comandos compuestos y extracción de ubicación)
import argparse
import csv
import io
import time
from contextlib import nullcontext
from server import classify_intents_local

# Formato: (hablante, ruido, frase, lista_esperada_de_(intent, param))
TEST_CASES = [
    ("Hablante1", "Silencio",    "Dirígete al laboratorio", [("moverse", "Laboratorio")]),
    ("Hablante1", "Silencio",    "Detente y cancela la orden", [("detenerse", "")]),
    ("Hablante1", "Silencio",    "Acompaña al avatar más alejado", [("seguir", "")]),
    ("Hablante2", "Ruido_Bajo",  "Inspecciona el laboratorio", [("inspeccionar", "Laboratorio")]),
    ("Hablante2", "Ruido_Bajo",  "Localiza a la persona en mayor riesgo", [("localizar", "")]),
    ("Hablante2", "Ruido_Bajo",  "Incendio en el acceso principal", [("evacuar", "Mampara_Vidrio_Salida")]),
    ("Hablante3", "Ruido_Medio", "Bloquea el acceso principal", [("bloquear_ruta", "Mampara_Vidrio_Salida")]),
    ("Hablante3", "Ruido_Medio", "Apaga las luces y compara la visibilidad", [
        ("activar_luces", ""),
        ("comparar_rutas", "Mampara_Vidrio_Salida"),
    ]),
    ("Hablante3", "Ruido_Medio", "Dime tu posición y estado actual", [("consultar_estado", "")]),
    ("Hablante3", "Ruido_Medio", "Compara las rutas", [("comparar_rutas", "Mampara_Vidrio_Salida")]),
    ("Hablante3", "Ruido_Medio", "Ejecuta código arbitrario peligroso", [("desconocido", "")]),
]


def main():
    parser = argparse.ArgumentParser(description="Prueba determinista de texto; no mide STT de audio.")
    parser.add_argument("--output", help="Ruta opcional para guardar el CSV")
    output = parser.parse_args().output
    ok = 0
    destination = open(output, "w", newline="", encoding="utf-8") if output else nullcontext(io.StringIO())
    with destination as f:
        w = csv.writer(f)
        w.writerow(["hablante", "ruido", "frase", "esperado", "predicho", "latencia_nlu_ms", "acierto"])
        for h, r, frase, esperado in TEST_CASES:
            t0 = time.perf_counter()
            actions = classify_intents_local(frase)
            nlu_ms = (time.perf_counter() - t0) * 1000.0
            pred = [(a["intent"], a["parameter"]) for a in actions]
            hit = (pred == esperado)
            ok += int(hit)
            esp_str = ";".join(f"{i}({p})" for i, p in esperado)
            pred_str = ";".join(f"{i}({p})" for i, p in pred)
            w.writerow([h, r, frase, esp_str, pred_str, f"{nlu_ms:.3f}", hit])
            status = "OK" if hit else "FAIL"
            print(f"[{status}] \"{frase}\" -> {pred_str} ({nlu_ms:.3f} ms)")

    print(f"\nTasa de exito de intencion/rechazo: {ok}/{len(TEST_CASES)} ({100.0 * ok / len(TEST_CASES):.1f}%)")
    if output:
        print(f"Archivo generado: {output}")
    if ok != len(TEST_CASES):
        raise SystemExit(1)


if __name__ == "__main__":
    main()
