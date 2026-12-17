# Ochin Backing Track

Plugin LV2 stereo per accompagnamento con sei stili di batteria e un loop MIDI
di basso Fingerstyle. Il controllo Tempo regola entrambi gli strumenti.
Attivare Drum Enable e Bass Enable separatamente. Il basso usa sempre
`patterns/bass/rock/01.mid` a 480 PPQN. Il clock è interno.

## Compilazione e prova su Linux

Servono CMake 3.16 o successivo, un compilatore C++17 e gli header LV2
(`lv2-dev` su Debian). Dalla radice del progetto eseguire

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j2
(cd build && ctest --output-on-failure)
```

Per l'installazione copiare l'intera cartella
`build/ochin_backing_track.lv2` in `~/.lv2/` e aggiornare la scansione
dei plugin nell'host. In alternativa `cmake --install build --prefix ~/.local`
installa in `~/.local/lib/lv2` se l'host usa quel percorso.

La build include i 249 WAV di basso convertiti a 48 kHz, le licenze e il MIDI.
Le banche Pick e Upright sono richieste anche se la selezione del timbro
non è ancora esposta. I WAV della batteria sono incorporati nel binario.
Dopo modifiche a questi WAV rigenerare l'header con `python3 embed_samples.py`.

## Crediti

- Drum samples provided by DrumGizmo.org. DRSKit, CC BY 4.0.
  Dettagli in [DRS-Kit-LICENSE.txt](samples/DRS-Kit-LICENSE.txt).
- FreePats FingerBassYR e PickedBassYR, Meatbass di D. Smolken.
  Documentazione e licenze CC0 nelle rispettive directory del bundle.
