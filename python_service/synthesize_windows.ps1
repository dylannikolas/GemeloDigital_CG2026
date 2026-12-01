$ErrorActionPreference = 'Stop'
[Console]::InputEncoding = [Text.UTF8Encoding]::new($false)
[Console]::OutputEncoding = [Text.UTF8Encoding]::new($false)
Add-Type -AssemblyName System.Speech
Add-Type -ReferencedAssemblies ([System.Speech.Synthesis.SpeechSynthesizer].Assembly.Location) -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.IO;
using System.Speech.Synthesis;
using System.Speech.AudioFormat;

public static class TimedSpeech {
    public sealed class Cue {
        public int id { get; set; }
        public double start { get; set; }
        public double end { get; set; }
    }
    public sealed class Result {
        public string audio { get; set; }
        public List<Cue> cues { get; set; }
        public string voice { get; set; }
    }
    public static Result Synthesize(string text, int rate, string preferred) {
        using (var synth = new SpeechSynthesizer())
        using (var stream = new MemoryStream()) {
            VoiceInfo voice = null;
            foreach (var item in synth.GetInstalledVoices()) {
                if (!item.Enabled || item.VoiceInfo.Culture.TwoLetterISOLanguageName != "es") continue;
                if (voice == null) voice = item.VoiceInfo;
                if (item.VoiceInfo.Name == preferred) { voice = item.VoiceInfo; break; }
            }
            if (voice == null) throw new InvalidOperationException("No hay una voz SAPI en espanol instalada.");
            synth.SelectVoice(voice.Name);
            synth.Rate = rate;
            var cues = new List<Cue>();
            synth.VisemeReached += (sender, e) => {
                lock (cues) cues.Add(new Cue { id = e.Viseme,
                    start = e.AudioPosition.TotalSeconds,
                    end = e.AudioPosition.TotalSeconds + e.Duration.TotalSeconds });
            };
            synth.SetOutputToAudioStream(stream, new SpeechAudioFormatInfo(16000, AudioBitsPerSample.Sixteen, AudioChannel.Mono));
            synth.Speak(text);
            synth.SetOutputToNull();
            byte[] pcm = stream.ToArray();
            byte[] wav;
            using (var container = new MemoryStream())
            using (var writer = new BinaryWriter(container)) {
                writer.Write(new byte[]{82,73,70,70}); writer.Write(36 + pcm.Length);
                writer.Write(new byte[]{87,65,86,69,102,109,116,32}); writer.Write(16);
                writer.Write((short)1); writer.Write((short)1); writer.Write(16000);
                writer.Write(32000); writer.Write((short)2); writer.Write((short)16);
                writer.Write(new byte[]{100,97,116,97}); writer.Write(pcm.Length); writer.Write(pcm);
                writer.Flush(); wav = container.ToArray();
            }
            cues.Sort((a, b) => a.start.CompareTo(b.start));
            return new Result { audio = BitConverter.ToString(wav).Replace("-", ""),
                                cues = cues, voice = voice.Name };
        }
    }
}
'@
$request = [Console]::In.ReadToEnd() | ConvertFrom-Json
[TimedSpeech]::Synthesize([string]$request.text, [int]$request.rate, [string]$request.voice) | ConvertTo-Json -Depth 5 -Compress
