import io
import json
import os
import unittest
from unittest.mock import patch
import wave
from http.server import HTTPServer
from threading import Thread
from urllib.request import Request, urlopen

from server import Handler, classify_intents_local, interpret, select_transcription, synthesize

class VoiceTests(unittest.TestCase):
    def test_negative_and_unspecified_do_not_act(self):
        for line in ("No bloquees el acceso principal", "Bloquea una ruta", "Laboratorio A"):
            self.assertEqual(classify_intents_local(line)[0]["intent"], "desconocido")

    def test_local_http_typed_turn(self):
        with HTTPServer(("127.0.0.1", 0), Handler) as service:
            worker = Thread(target=service.serve_forever, daemon=True)
            worker.start()
            try:
                with patch.dict(os.environ, {"OLLAMA_MODEL": "", "VOICE_LOG_METRICS": "0"}):
                    req = Request(f"http://127.0.0.1:{service.server_port}/interpret",
                                  data=json.dumps({"text": "Dime tu posicion actual"}).encode(),
                                  headers={"Content-Type": "application/json"})
                    with urlopen(req, timeout=3) as response:
                        result = json.load(response)
                self.assertEqual(result["interpreter"], "reglas")
                self.assertEqual(result["actions"][0]["intent"], "consultar_estado")
                self.assertEqual(result["stt_status"], "texto")
            finally:
                service.shutdown()
                worker.join(timeout=3)

    def test_stt_confidence(self):
        self.assertEqual(select_transcription({"alternative": [
            {"transcript": "evacuar", "confidence": 0.3}]}), ("", "confianza_baja"))
        self.assertEqual(select_transcription({"alternative": [
            {"transcript": "evacuar"}]}), ("evacuar", "confianza_no_informada"))

    def test_both_doors(self):
        self.assertEqual(
            classify_intents_local("Bloquea la puerta este"),
            [{"intent": "bloquear_ruta", "parameter": "Puerta_Este_LabA"}])

    def test_contextual_model_and_fallback(self):
        scene = {"available_nodes": ["Puerta_Este_LabA"], "blocked_nodes": ["Puerta_Este_LabA"]}
        class Mock:
            def __init__(self, intent):
                self.intent = intent
            def open(self, req, timeout):
                assert req.full_url == "http://127.0.0.1:11434/api/chat"
                assert "blocked_nodes" in json.loads(req.data)["messages"][1]["content"]
                answer = {"actions": [{"intent": self.intent, "parameter": "Puerta_Este_LabA"}]}
                return io.BytesIO(json.dumps({"message": {"content": json.dumps(answer)}}).encode())
        with patch.dict(os.environ, {"OLLAMA_MODEL": "test-local"}):
            self.assertEqual(interpret("Verifica la puerta este", scene, Mock("inspeccionar"))[1], "ollama_local")
            self.assertEqual(interpret("Verifica la puerta este", scene, Mock("fuera_del_esquema"))[1], "reglas_fallback")

    @unittest.skipUnless(os.name == "nt", "Requiere Windows y una voz SAPI en espanol")
    def test_wav_and_real_cues(self):
        result = synthesize("Buenos dias, esta es una prueba de evacuacion y de sincronizacion de los labios.")
        with wave.open(io.BytesIO(bytes.fromhex(result["audio"]))) as audio:
            seconds = audio.getnframes() / audio.getframerate()
        self.assertGreater(seconds, 1.0)
        self.assertGreaterEqual(len({cue["viseme"] for cue in result["visemes"]} - {0}), 6)
        self.assertGreaterEqual(result["visemes"][0]["start"], 0.0)
        self.assertLessEqual(result["visemes"][-1]["end"], seconds + 0.20)


if __name__ == "__main__":
    unittest.main()
