import os
import re
import csv
import json
import time
import unicodedata
import subprocess
from urllib.request import Request, build_opener, ProxyHandler
from pathlib import Path
from http.server import BaseHTTPRequestHandler, HTTPServer
from dotenv import load_dotenv

load_dotenv()

try:
    import speech_recognition as sr
except ImportError:
    sr = None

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
    if os.getenv("VOICE_LOG_METRICS", "0") != "1":
        return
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
    ("Puerta_Este_LabA",         re.compile(r"\bpuerta\s+este\b")),
    ("Puerta_Oeste_LabA",        re.compile(r"\bpuerta\s+oeste\b")),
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
        return loc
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
    return None, ""


def classify_intents_local(text: str):
    """Clasificador determinista por reglas con regex \\b y soporte de comandos compuestos."""
    norm_full = normalize_text(text)
    if not norm_full.strip() or re.search(r"\b(?:no|nunca)\s+(?:bloque\w*|cierre\w*|cierr\w*|apag\w*|activ\w*|muev\w*|evacu\w*|siga\w*|vaya\w*|ejecut\w*)\b", norm_full):
        return [{"intent": "desconocido", "parameter": ""}]

    full_loc = extract_location(norm_full)
    clauses = [c.strip() for c in CLAUSE_SPLIT_RE.split(norm_full) if c.strip()]

    actions = []
    seen = set()
    for clause in clauses:
        intent, param = _classify_single_clause(clause, full_loc)
        if intent is None:
            continue
        if intent == "bloquear_ruta" and not param:
            return [{"intent": "desconocido", "parameter": ""}]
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


BLOCKABLE = {"Pasillo_Centro", "Mampara_Vidrio_Salida", "Escalera_01_Piso3",
             "Puerta_Este_LabA", "Puerta_Oeste_LabA"}
DESTINATION_ACTIONS = {"moverse", "inspeccionar", "evacuar", "bloquear_ruta", "comparar_rutas"}
REJECTED = [{"intent": "desconocido", "parameter": ""}]


def validate_model_actions(output, scene):
    available = set(scene.get("available_nodes", []))
    known = {name for name, _ in INTENT_PATTERNS}
    if not isinstance(output, dict) or set(output) != {"actions"}:
        raise ValueError("objeto de acciones invalido")
    actions = output["actions"]
    if not isinstance(actions, list) or not 1 <= len(actions) <= 5:
        raise ValueError("cantidad de acciones invalida")
    for action in actions:
        if not isinstance(action, dict) or set(action) != {"intent", "parameter"}:
            raise ValueError("campos invalidos")
        intent, param = action["intent"], action["parameter"]
        if not isinstance(intent, str) or not isinstance(param, str):
            raise ValueError("tipos invalidos")
        if intent == "desconocido" and len(actions) == 1 and not param:
            return REJECTED
        if intent not in known:
            raise ValueError("accion no permitida")
        if intent in DESTINATION_ACTIONS and param not in available:
            raise ValueError("falta un destino reconocido")
        if intent not in DESTINATION_ACTIONS and param:
            raise ValueError("parametro no aplicable")
        if intent == "bloquear_ruta" and param not in BLOCKABLE:
            raise ValueError("obstaculo no disponible")
    return actions


def interpret(text, scene, opener=None):
    local = classify_intents_local(text)
    model = os.getenv("OLLAMA_MODEL", "").strip()
    if not model or not text.strip():
        return local, "reglas"
    # No se permite que el modelo reinterprete negaciones peligrosas como orden afirmativa.
    if re.search(r"\b(?:no|nunca)\s+(?:bloque\w*|cierr\w*|apag\w*|activ\w*|muev\w*|evacu\w*)\b", normalize_text(text)):
        return REJECTED, "guardia"
    fields = ("scenario", "avatar_pos", "target_avatar", "blocked_nodes", "available_nodes",
              "evacuated", "trapped", "blackout", "emergency_lights")
    state = {key: scene[key] for key in fields if key in scene}
    names = [name for name, _ in INTENT_PATTERNS] + ["desconocido"]
    schema = {"type": "object", "additionalProperties": False, "required": ["actions"],
              "properties": {"actions": {"type": "array", "minItems": 1, "maxItems": 5,
                "items": {"type": "object", "additionalProperties": False,
                          "required": ["intent", "parameter"],
                          "properties": {"intent": {"enum": names}, "parameter": {"type": "string"}}}}}}
    request = {"model": model, "stream": False, "format": schema, "options": {"temperature": 0, "num_predict": 180},
               "messages": [
                   {"role": "system", "content": (
                       "Clasifica exclusivamente comandos del simulador academico. Devuelve actions en secuencia. "
                       "Los comandos con destino (moverse, inspeccionar, evacuar, bloquear_ruta, comparar_rutas) "
                       "requieren un nodo exacto de available_nodes; comparar_rutas consulta desde la ubicacion "
                       "actual, con destino Salida_Principal_Piso1. Para los demas usa parameter vacio. "
                       "Si la orden es ambigua, negativa, no autorizada o no corresponde al simulador, "
                       "devuelve una unica accion desconocido con parametro vacio. No inventes posiciones ni resultados.")},
                   {"role": "user", "content": json.dumps({"transcripcion": text[:500], "estado": state})}]}
    try:
        client = opener or build_opener(ProxyHandler({}))
        conn = Request("http://127.0.0.1:11434/api/chat", data=json.dumps(request).encode("utf-8"),
                       headers={"Content-Type": "application/json"}, method="POST")
        with client.open(conn, timeout=7) as response:
            output = json.loads(response.read(100000))
        return validate_model_actions(json.loads(output["message"]["content"]), scene), "ollama_local"
    except (OSError, ValueError, KeyError, TypeError):
        return local, "reglas_fallback"


# Agrupa los visemas nativos de SAPI en siete formas visibles, más silencio.
SAPI_SHAPES = (0, 1, 1, 4, 2, 2, 3, 5, 4, 4, 4, 1, 2, 5, 3, 6, 6, 3, 6, 2, 2, 7)


def synthesize(text):
    if os.name != "nt" or not text.strip():
        return {"audio": "", "visemes": [], "voice": ""}
    request = {"text": text[:800], "rate": max(-10, min(10, int(os.getenv("SAPI_RATE", "0")))),
               "voice": os.getenv("SAPI_VOICE", "")}
    script = Path(__file__).with_name("synthesize_windows.ps1")
    result = subprocess.run(
        ["powershell.exe", "-NoProfile", "-NonInteractive", "-ExecutionPolicy", "RemoteSigned", "-File", str(script)],
        input=json.dumps(request), capture_output=True, encoding="utf-8", errors="replace", timeout=15,
        check=True, creationflags=subprocess.CREATE_NO_WINDOW,
    )
    data = json.loads(result.stdout)
    data["visemes"] = [{"viseme": SAPI_SHAPES[c["id"]], "start": c["start"], "end": c["end"]}
                       for c in data.pop("cues") if 0 <= c["id"] < len(SAPI_SHAPES)]
    return data


def select_transcription(result, threshold=0.55):
    if not isinstance(result, dict):
        return "", "sin_transcripcion"
    alternatives = result.get("alternative", [])
    for item in alternatives:
        transcript = item.get("transcript", "").strip()
        confidence = item.get("confidence")
        if transcript and (confidence is None or confidence >= threshold):
            return transcript, "ok" if confidence is not None else "confianza_no_informada"
    return "", "confianza_baja" if alternatives else "sin_transcripcion"


def listen_microphone():
    """Detecta el fin de la captura; STT externo solo cuando el usuario lo inicia."""
    if sr is None:
        return "", "microfono_no_disponible", None
    r = sr.Recognizer()
    r.operation_timeout = 6
    try:
        with sr.Microphone() as source:
            r.adjust_for_ambient_noise(source, duration=0.4)
            audio = r.listen(source, timeout=6, phrase_time_limit=8)
        captured = time.perf_counter()
    except sr.WaitTimeoutError:
        return "", "silencio", None
    except Exception:
        return "", "microfono_no_disponible", None
    try:
        result = r.recognize_google(audio, language=os.getenv("STT_LANGUAGE", "es-PE"), show_all=True)
        transcript, status = select_transcription(result)
        return transcript, status, captured
    except sr.RequestError:
        return "", "error_red_stt", captured
    except Exception:
        return "", "sin_transcripcion", captured


class Handler(BaseHTTPRequestHandler):
    def _send_json(self, data: dict, code=200):
        body = json.dumps(data, ensure_ascii=False).encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_POST(self):
        try:
            length = int(self.headers.get("Content-Length", 0))
            if not 0 <= length <= 32768:
                return self._send_json({"error": "peticion demasiado grande"}, 413)
            raw = self.rfile.read(length).decode("utf-8") if length else "{}"
            payload = json.loads(raw)
            if not isinstance(payload, dict):
                raise ValueError("se requiere un objeto")
        except (ValueError, UnicodeError):
            return self._send_json({"error": "JSON invalido"}, 400)

        if self.path in ("/voice_turn", "/interpret"):
            if self.path == "/interpret" and not isinstance(payload.get("text"), str):
                return self._send_json({"error": "texto requerido"}, 400)
            t_total_0 = time.perf_counter()

            t_stt_0 = time.perf_counter()
            transcript, stt_status, captured = (listen_microphone() if self.path == "/voice_turn"
                                               else (payload["text"][:500], "texto", None))
            simulated = stt_status == "microfono_no_disponible"
            stt_ms = (time.perf_counter() - t_stt_0) * 1000.0

            t_nlu_0 = time.perf_counter()
            actions, interpreter = interpret(transcript, payload)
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
                "interpreter": interpreter,
                "stt_status": stt_status,
                "post_capture_ms": (round((time.perf_counter() - captured) * 1000, 3)
                                    if captured is not None else None),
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
            if not isinstance(text, str):
                return self._send_json({"error": "texto invalido"}, 400)
            t_tts_0 = time.perf_counter()
            try:
                result = synthesize(text)
            except (OSError, ValueError, subprocess.SubprocessError) as exc:
                print("[TTS] No se pudo sintetizar:", type(exc).__name__)
                result = {"audio": "", "visemes": [], "voice": ""}
            tts_ms = (time.perf_counter() - t_tts_0) * 1000.0
            result["tts_latency_ms"] = round(tts_ms, 3)
            _log_metric_row("speak", not bool(result["audio"]), "", [], 0.0, 0.0, tts_ms, tts_ms)
            self._send_json(result)
        else:
            self._send_json({"error": "endpoint no encontrado"}, 404)


if __name__ == "__main__":
    port = 8765  # debe coincidir con el cliente C++
    print(f"=== Microservicio STT/NLU/TTS activo en http://127.0.0.1:{port} ===")
    HTTPServer(("127.0.0.1", port), Handler).serve_forever()
