import os
import re
import csv
import json
import time
import unicodedata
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
    tts_engine.setProperty("rate", int(os.getenv("TTS_RATE", "165")))
except Exception:
    tts_engine = None

BASE_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LOG_CSV = os.path.join(BASE_DIR, "stt_tts_metrics.csv")
CSV_HEADERS = [
    "timestamp",
    "event",
    "simulated",
    "transcript",
    "intents",
    "parameters",
    "stt_latency_ms",
    "nlu_latency_ms",
    "tts_latency_ms",
    "total_latency_ms",
]


def _ensure_metrics_csv():
    needs_header = (not os.path.exists(LOG_CSV)) or (os.path.getsize(LOG_CSV) == 0)
    if needs_header:
        with open(LOG_CSV, "w", newline="", encoding="utf-8") as f:
            csv.writer(f).writerow(CSV_HEADERS)


def _log_metric_row(
    event: str,
    simulated: bool,
    transcript: str,
    actions: list,
    stt_ms: float,
    nlu_ms: float,
    tts_ms: float,
    total_ms: float,
):
    _ensure_metrics_csv()
    intents_str = ";".join(a["intent"] for a in actions) if actions else ""
    params_str = ";".join(a["parameter"] for a in actions) if actions else ""
    with open(LOG_CSV, "a", newline="", encoding="utf-8") as f:
        csv.writer(f).writerow([
            time.strftime("%Y-%m-%d %H:%M:%S"),
            event,
            "true" if simulated else "false",
            transcript,
            intents_str,
            params_str,
            f"{stt_ms:.3f}",
            f"{nlu_ms:.3f}",
            f"{tts_ms:.3f}",
            f"{total_ms:.3f}",
        ])


def normalize_text(text: str) -> str:
    """Quita prefijo [SIMULADO], acentos y pasa a minúsculas para evaluación determinista."""
    cleaned = re.sub(r"^\s*\[simulado\]\s*", "", text or "", flags=re.IGNORECASE)
    nfd = unicodedata.normalize("NFD", cleaned.lower())
    return "".join(ch for ch in nfd if unicodedata.category(ch) != "Mn")


# Patrones con límites de palabra (\b) para evitar falsos positivos (ej. "compara" != "para")
INTENT_PATTERNS = [
    ("detenerse",       re.compile(r"\b(?:detente|detenerse|para|parar|cancela|cancelar|alto|stop)\b")),
    ("evacuar",         re.compile(r"\b(?:incendio|fuego|evacua|evacuar|evacuacion|llamas)\b")),
    ("seguir",          re.compile(r"\b(?:acompana|acompanar|sigue|seguir|alejado|auxilia|auxiliar)\b")),
    ("activar_luces",   re.compile(r"\b(?:luces|luz|apaga|apagar|emergencia|oscuridad|apagon)\b")),
    ("bloquear_ruta",   re.compile(r"\b(?:bloquea|bloquear|cierra|cerrar|obstaculo|obstruye|obstruir)\b")),
    ("comparar_rutas",  re.compile(r"\b(?:compara|comparar|alternativa|distancia|visibilidad)\b")),
    ("inspeccionar",    re.compile(r"\b(?:inspecciona|inspeccionar|verifica|verificar|revisa|revisar)\b")),
    ("localizar",       re.compile(r"\b(?:localiza|localizar|riesgo|donde\s+esta|encuentra|ubica|ubicar)\b")),
    ("consultar_estado", re.compile(r"\b(?:posicion|estado|cuantos|reporte)\b")),
    ("moverse",         re.compile(r"\b(?:ve|dirigete|muevete|anda|ir|camina)\b")),
]

LOCATION_PATTERNS = [
    ("Mampara_Vidrio_Salida",    re.compile(r"\b(?:acceso\s+principal|entrada\s+principal|salida\s+principal|mampara(?:\s+de\s+vidrio)?|salida\s+unica)\b")),
    ("Escalera_01_Piso3",        re.compile(r"\b(?:escalera(?:\s*0?1)?|escaleras)\b")),
    ("Laboratorio_A",            re.compile(r"\b(?:laboratorio\s*a|lab\s*a)\b")),
    ("Laboratorio_C",            re.compile(r"\b(?:laboratorio\s*c|lab\s*c)\b")),
    ("Laboratorio_Computo_Oeste", re.compile(r"\b(?:laboratorio(?:\s+de\s+computo)?\s+oeste|lab\s+oeste)\b")),
    ("Laboratorio",              re.compile(r"\b(?:laboratorio|lab)\b")),
    ("Pasillo_Centro",           re.compile(r"\b(?:pasillo\s+centro|pasillo\s+central)\b")),
    ("Pasillo_Sur",              re.compile(r"\b(?:pasillo\s+sur)\b")),
    ("Oficina",                  re.compile(r"\b(?:oficina|direccion)\b")),
]

CLAUSE_SPLIT_RE = re.compile(r"(?:[,;.]|\b(?:y|luego|despues|ademas)\b)")


def extract_location(norm_text: str) -> str:
    for label, pattern in LOCATION_PATTERNS:
        if pattern.search(norm_text):
            return label
    return ""


def _default_parameter_for_intent(intent: str, clause_loc: str, full_loc: str) -> str:
    loc = clause_loc or full_loc
    if intent == "evacuar":
        return loc if loc else "Laboratorio_A"
    if intent == "bloquear_ruta":
        return loc if loc else "Pasillo_Sur"
    if intent == "comparar_rutas":
        return loc if loc else "Mampara_Vidrio_Salida"
    if intent == "inspeccionar":
        return loc if loc else "Laboratorio"
    if intent == "moverse":
        return loc if loc else "Laboratorio"
    return ""


def _classify_single_clause(norm_clause: str, full_loc: str):
    clause_loc = extract_location(norm_clause)
    # Caso especial: "verifica si la salida esta bloqueada" es inspeccion, no bloquear_ruta
    if re.search(r"\b(?:verifica|verificar|inspecciona|inspeccionar|revisa|revisar)\b", norm_clause):
        return "inspeccionar", _default_parameter_for_intent("inspeccionar", clause_loc, full_loc)

    for intent, pattern in INTENT_PATTERNS:
        if pattern.search(norm_clause):
            return intent, _default_parameter_for_intent(intent, clause_loc, full_loc)

    # Si solo se menciono un destino sin verbo explicito
    if clause_loc:
        return "moverse", clause_loc
    return None, ""


def classify_intents_local(text: str):
    """Clasificador determinista por reglas con regex \\b y soporte de comandos compuestos."""
    norm_full = normalize_text(text)
    if not norm_full.strip():
        return [{"intent": "desconocido", "parameter": ""}]

    full_loc = extract_location(norm_full)
    clauses = [c.strip() for c in CLAUSE_SPLIT_RE.split(norm_full) if c.strip()]

    actions = []
    seen = set()
    for clause in clauses:
        intent, param = _classify_single_clause(clause, full_loc)
        if intent is None:
            continue
        key = (intent, param)
        if key not in seen:
            seen.add(key)
            actions.append({"intent": intent, "parameter": param})

    if not actions:
        return [{"intent": "desconocido", "parameter": ""}]
    return actions


def classify_intent_local(text: str):
    """Compatibilidad con llamadas de intención única: devuelve la acción principal (intent, param)."""
    actions = classify_intents_local(text)
    return actions[0]["intent"], actions[0]["parameter"]


def generate_visemes(text: str):
    """Genera línea temporal de 6 visemas (0..5)."""
    cues = []
    t = 0.0
    for ch in text.lower():
        v = 0
        if ch in "aá":
            v = 1
        elif ch in "eé":
            v = 2
        elif ch in "iíy":
            v = 3
        elif ch in "oó":
            v = 4
        elif ch in "uúmpb":
            v = 5
        if v > 0:
            cues.append({"viseme": v, "start": round(t, 3), "end": round(t + 0.085, 3)})
        t += 0.062
    return cues


def listen_microphone():
    """Captura voz con micrófono real (Google Web Speech) o devuelve fallback explícito [SIMULADO]."""
    fallback_text = "[SIMULADO] Dirígete al laboratorio y verifica si la Mampara de Vidrio (Salida Única) está bloqueada"
    if sr is None:
        return fallback_text, True

    r = sr.Recognizer()
    try:
        with sr.Microphone() as source:
            print("[STT] Escuchando micrófono...")
            r.adjust_for_ambient_noise(source, duration=0.4)
            audio = r.listen(source, timeout=6, phrase_time_limit=8)
    except Exception as e:
        print(f"[STT] Micrófono no disponible ({e}). Usando fallback simulado.")
        return fallback_text, True

    try:
        lang = os.getenv("STT_LANGUAGE", "es-PE")
        text = r.recognize_google(audio, language=lang)
        print(f"[STT] Transcripción: {text}")
        return text, False
    except Exception as e:
        print(f"[STT] Error/Silencio: {e}")
        return "", False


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
            t_total_0 = time.perf_counter()

            t_stt_0 = time.perf_counter()
            transcript, simulated = listen_microphone()
            stt_ms = (time.perf_counter() - t_stt_0) * 1000.0

            t_nlu_0 = time.perf_counter()
            actions = classify_intents_local(transcript)
            nlu_ms = (time.perf_counter() - t_nlu_0) * 1000.0

            total_ms = (time.perf_counter() - t_total_0) * 1000.0

            _log_metric_row(
                event="voice_turn",
                simulated=simulated,
                transcript=transcript,
                actions=actions,
                stt_ms=stt_ms,
                nlu_ms=nlu_ms,
                tts_ms=0.0,
                total_ms=total_ms,
            )

            self._send_json({
                "transcript": transcript,
                "simulated": simulated,
                "intent": actions[0]["intent"],
                "parameter": actions[0]["parameter"],
                "actions": actions,
                "stt_latency_ms": round(stt_ms, 3),
                "nlu_latency_ms": round(nlu_ms, 3),
                "latency_ms": round(total_ms, 3),
            })

        elif self.path == "/speak":
            text = payload.get("text", "")
            t_tts_0 = time.perf_counter()
            visemes = generate_visemes(text)
            audio_played = False
            if tts_engine is not None and text:
                try:
                    tts_engine.say(text)
                    tts_engine.runAndWait()
                    audio_played = True
                except Exception as e:
                    print(f"[TTS] Error reproduciendo audio: {e}")
            tts_ms = (time.perf_counter() - t_tts_0) * 1000.0

            _log_metric_row(
                event="speak",
                simulated=(not audio_played),
                transcript=text,
                actions=[],
                stt_ms=0.0,
                nlu_ms=0.0,
                tts_ms=tts_ms,
                total_ms=tts_ms,
            )

            self._send_json({
                "status": "ok",
                "audio_played": audio_played,
                "simulated": (not audio_played),
                "tts_latency_ms": round(tts_ms, 3),
                "visemes": visemes,
            })
        else:
            self._send_json({"error": "endpoint no encontrado"}, 404)


if __name__ == "__main__":
    port = int(os.getenv("VOICE_SERVER_PORT", "8765"))
    print(f"=== Microservicio STT/NLU/TTS activo en http://127.0.0.1:{port} ===")
    HTTPServer(("127.0.0.1", port), Handler).serve_forever()
