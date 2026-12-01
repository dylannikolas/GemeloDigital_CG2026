import os
import json
import time
import csv
from http.server import BaseHTTPRequestHandler, HTTPServer
from dotenv import load_dotenv

load_dotenv()

try:
    import speech_recognition as sr
except ImportError:
    sr = None

try:
    import pyttsx3
    tts_engine = pyttsx3.init()
    tts_engine.setProperty("rate", 165)
except Exception:
    tts_engine = None

LOG_CSV = "stt_tts_metrics.csv"
if not os.path.exists(LOG_CSV):
    with open(LOG_CSV, "w", newline="", encoding="utf-8") as f:
        csv.writer(f).writerow(["timestamp", "transcript", "intent", "parameter", "latency_ms"])


def classify_intent_local(text: str):
    # Clasificador determinista de las 10 intenciones obligatorias (3er piso con salida unica en Mampara de Vidrio)
    t = text.lower()
    if any(k in t for k in ["detente", "para", "cancela", "alto"]):
        return "detenerse", ""
    if any(k in t for k in ["incendio", "fuego", "evacua", "evacuar"]):
        return "evacuar", "Laboratorio_A"
    if any(k in t for k in ["acompaña", "acompana", "sigue", "alejado", "auxilia"]):
        return "seguir", ""
    if any(k in t for k in ["luces", "apaga", "emergencia", "oscuridad"]):
        return "activar_luces", ""
    if any(k in t for k in ["bloquea", "bloquear", "cierra", "obstaculo"]):
        if any(k in t for k in ["mampara", "escalera", "vidrio", "salida"]):
            return "bloquear_ruta", "Mampara_Vidrio_Salida"
        return "bloquear_ruta", "Pasillo_Sur"
    if any(k in t for k in ["compara", "comparar", "alternativa", "distancia"]):
        return "comparar_rutas", "Mampara_Vidrio_Salida"
    if any(k in t for k in ["inspecciona", "verifica", "revisa"]):
        return "inspeccionar", "Laboratorio"
    if any(k in t for k in ["localiza", "riesgo", "donde esta", "encuentra"]):
        return "localizar", ""
    if any(k in t for k in ["posicion", "estado", "cuantos", "reporte"]):
        return "consultar_estado", ""
    if any(k in t for k in ["ve", "dirigete", "muevete", "anda", "laboratorio", "oficina", "mampara"]):
        if "oficina" in t:
            dest = "Oficina"
        elif "mampara" in t:
            dest = "Mampara_Vidrio_Salida"
        else:
            dest = "Laboratorio"
        return "moverse", dest
    return "desconocido", ""


def generate_visemes(text: str):
    # Genera linea temporal de 6 visemas (0..5)
    cues = []
    t = 0.0
    for ch in text.lower():
        v = 0
        if ch in "aá": v = 1
        elif ch in "eé": v = 2
        elif ch in "iíy": v = 3
        elif ch in "oó": v = 4
        elif ch in "uúmpb": v = 5
        if v > 0:
            cues.append({"viseme": v, "start": round(t, 3), "end": round(t + 0.085, 3)})
        t += 0.062
    return cues


def listen_microphone():
    if sr is None:
        return "Dirígete al laboratorio y verifica si la Mampara de Vidrio (Salida Única) está bloqueada"
    r = sr.Recognizer()
    with sr.Microphone() as source:
        print("[STT] Escuchando micrófono...")
        r.adjust_for_ambient_noise(source, duration=0.4)
        audio = r.listen(source, timeout=6, phrase_time_limit=8)
    try:
        text = r.recognize_google(audio, language="es-PE")
        print(f"[STT] Transcripción: {text}")
        return text
    except Exception as e:
        print(f"[STT] Error/Silencio: {e}")
        return ""


class Handler(BaseHTTPRequestHandler):
    def _send_json(self, data: dict, code=200):
        body = json.dumps(data, ensure_ascii=False).encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_POST(self):
        length = int(self.headers.get("Content-Length", 0))
        raw = self.rfile.read(length).decode("utf-8") if length > 0 else "{}"
        payload = json.loads(raw) if raw else {}

        if self.path == "/voice_turn":
            t0 = time.time()
            transcript = listen_microphone()
            intent, param = classify_intent_local(transcript)
            latency_ms = round((time.time() - t0) * 1000.0, 2)

            with open(LOG_CSV, "a", newline="", encoding="utf-8") as f:
                csv.writer(f).writerow([time.strftime("%Y-%m-%d %H:%M:%S"), transcript, intent, param, latency_ms])

            self._send_json({
                "transcript": transcript,
                "intent": intent,
                "parameter": param,
                "latency_ms": latency_ms
            })

        elif self.path == "/speak":
            text = payload.get("text", "")
            visemes = generate_visemes(text)
            if tts_engine is not None and text:
                try:
                    tts_engine.say(text)
                    tts_engine.runAndWait()
                except Exception as e:
                    print(f"[TTS] Error reproduciendo audio: {e}")
            self._send_json({"status": "ok", "visemes": visemes})
        else:
            self._send_json({"error": "endpoint no encontrado"}, 404)


if __name__ == "__main__":
    print("=== Microservicio STT/IA/TTS activo en http://127.0.0.1:8765 ===")
    HTTPServer(("127.0.0.1", 8765), Handler).serve_forever()
