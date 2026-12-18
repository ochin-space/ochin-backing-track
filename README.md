# Ochin Backing Track

Ochin Backing Track is a stereo LV2 plugin for practicing with a live instrument.
It mixes the input signal with a sampled drum kit and a looping electric bass
line. Both instruments follow one internal tempo. You can play either part on
its own or bring the other part in while the groove is running.

Each part has six styles and two factory patterns per style. Mix any drum
loop with any bass loop, or upload your own MIDI files in PiPedal. Choose
Fingerstyle, Pick or Upright and transpose the bass independently. The
plugin has no live MIDI input, chord recognition or host transport sync.
PiPedal renders the control groups and file pickers from the LV2 metadata.

[First session](#first-session-in-pipedal) · [Build](#build-from-source) ·
[Install](#installation) · [Controls](#controls) · [Architecture](#architecture) ·
[Patterns](#writing-a-bass-pattern) · [Tests](#verification-and-troubleshooting)

## First session in PiPedal

1. Build and install the plugin as described below. Save your current preset
   before restarting PiPedal. Restarting briefly interrupts audio.
2. Reload the PiPedal interface. Add **Ochin Backing Track** to the pedalboard.
   For an undistorted backing track, place it after your instrument effects.
   Effects placed after this plugin process the entire mix.
3. Start with a low monitoring level. Leave **Instrument Volume** at 1.
   Play a few notes to check the input.
4. Select **Rock**, set **Tempo (BPM)** to 100 and enable **Drum Enable**.
   Expect a kick on beats 1 and 3 and a snare on beats 2 and 4.
5. Turn on **Bass Enable**. The bass joins at the next scheduled note.
   The one-bar riff takes 2.4 seconds at 100 BPM.
6. Adjust Drum Volume and Bass Volume independently. Set Instrument Volume
   to zero to hear the backing alone. Disable both parts to reset the clock.
   Enable both together from a saved preset to start at the first beat.
7. Save the settings in a PiPedal preset. The plugin has no internal preset
   browser. PiPedal stores the exposed control values.

### Change the groove

Instrument Volume has its own group. Each instrument has two adjacent groups.

| Group | Controls |
|---|---|
| Drums Base | Pattern, enable, tempo, volume, style and Drum MIDI |
| Drums Controls | Kick, snare, hi-hat and ride levels |
| Bass Base | Enable, volume, style, pattern and Bass MIDI |
| Bass Controls | Instrument and key |

**Factory Meter** sets one shared time signature for both Original and
Variation parts. Choose 4/4 (default), 2/4, 3/4, 5/4, 7/4, 3/8, 5/8, 6/8,
7/8, 9/8 or 12/8. Changes take effect together at the next bar. When an
enabled part plays an external MIDI file, the selector stays visible but
has no effect. Both parts follow the file's meter, including any meter
changes. Returning to factory playback restores the selected meter.

**Tempo (BPM)** sets the speed of both parts.
Each Style selector applies only to its own instrument. **Original** selects
01.mid and **Variation** selects 02.mid for that style. Try Blues on both
parts, then change Bass Instrument to Upright and switch the drum variation.

While playing, changes to styles, patterns, instrument and key take effect
on the next bar. In 4/4 at 100 BPM the wait can be up to 2.4 seconds. The
unchanged part keeps its position, including in longer loops. Already
triggered voices can finish. When stopped, changes apply on the next start.

### Paired MIDI examples

The ZIP includes two extra four-bar arrangements per style. Choose the same
combined file in both pickers, or use matching filenames in `bass/` and
`drums/`. Set both Pattern controls to **MIDI File**.
The numbers 03 and 04 are filenames, not extra Pattern menu values.
The four bars follow E, A, E and B. Keep Bass Key at E for the original
pitch classes. Try 100 BPM to start, then adjust the shared tempo by ear.

| Folder | 03 | 04 |
|---|---|---|
| rock | Overdrive (4/4) | Three-Lanes (3/4) |
| pop | Glass-Lights (4/4) | Carousel (3/8) |
| blues | Shuffle (4/4) | Slow-Burn (6/8) |
| half_time | Low-Tide (4/4) | After-Dark (4/4) |
| jazz | Blue-Walk (4/4) | Waltz (3/4) |
| bossa_nova | Copacabana (4/4) | Quiet-Bay (4/4) |

### Use your own MIDI files in PiPedal

Both pickers browse **OchinMidiLoops**. Upload [Ochin-MIDI.zip](Ochin-MIDI.zip)
once. It includes 24 combined arrangements and their 48 individual parts.

#### Play a combined arrangement

1. In **Drums Base**, open **Drum MIDI** and select `Ochin-MIDI/rock/01.mid`.
2. In **Bass Base**, open **Bass MIDI** and select the same file.
3. Set **Drum Pattern** and **Bass Pattern** to **MIDI File**, enable both
   parts and set the tempo in PiPedal.

When a file contains notes on both channels 1 and 10, Bass plays channel 1
and Drums plays channel 10. Other channels are ignored in these files.
Track order is irrelevant. Each part follows the file's length and time
signatures. If either channel is absent, the picker reads all channels
as a single part.

#### Mix parts from different files

For example, select `Ochin-MIDI/drums/jazz/02.mid` for drums and
`Ochin-MIDI/bass/rock/01.mid` for bass. You can also use a combined file
in one picker and a factory loop in the other part.

1. Open **Drum MIDI** or **Bass MIDI** in the corresponding Base group.
   Use the file picker to upload or select a .mid or .midi file. Export
   individual or combined parts from your DAW. See [MIDI requirements](#writing-a-bass-pattern).
2. Set **Drum Pattern** or **Bass Pattern** to **MIDI File**. The selected
   file replaces the factory sequence for that part. Style is ignored in
   this mode. With no file selected, that part is silent.
3. Enable the part. Keep **Bass Key** at **E** to preserve the file's pitch
   classes. The plugin does not detect the key. For a file written in C,
   choosing F raises it by one semitone, resulting in C sharp.
4. Save the preset after the upload finishes. The plugin stores file paths
   using LV2 State. Keep the referenced files available on the host. A
   preset does not embed the MIDI bytes.
5. Select Original or Variation to return to a factory loop. You can keep
   a custom file selected for later use.

The file controls use LV2 Atom, Patch, URID and Worker. A host without
these features can still play factory loops. Loading runs outside the
audio callback. The next bar after successful preparation activates the
replacement. An invalid replacement leaves the previous file selected.
Check the service log for file errors.

#### Create a MIDI pack

To create your own pack, put the parts in subdirectories such as bass/ and
drums/ under a folder named MyLoops. On a computer with Python 3, run

```sh
python3 scripts/pack_midi.py MyLoops MyLoops.zip
```

The script preserves subfolders, normalizes .mid and .midi extensions to
.mid, and checks file headers and sizes. It adds a ZIP comment to small
archives to reduce the chance of a short HTTP request being buffered by
PiPedal. No MIDI data is changed. Standard ZIP tools also work. Use lowercase
.zip and .mid extensions and a single root folder. Use a fresh folder name
to avoid overwriting earlier uploads. If the browser reports an upload
failure, check the service log before retrying. A parser error after upload
means the clip reached the plugin and must meet the MIDI requirements below.

## Build from source

### Requirements

Use a Linux system with a C++17 compiler, CMake 3.16 or later and LV2 headers.
Build on the target device or use a compatible toolchain. A desktop x86-64
shared library cannot run on an ARM64 Pi. The bundle occupies about 90 MiB.
Allow additional space for the source tree, build, installation and backups.

On Debian or Raspberry Pi OS with APT, install the build dependencies with

```sh
sudo apt update
sudo apt install build-essential cmake git lv2-dev
```

Python 3 is optional for regenerating drum data and MIDI loops. The normal build uses
the checked-in header and converted bass files. No sample download, MIDI
library, SFZ player or Python package is required.

### Get the source

To get the source and all required samples, clone the development branch.

```sh
git clone --branch feature/drum-patterns https://github.com/ochin-space/ochin-backing-track.git
cd ochin-backing-track
```

Run the following commands from the directory containing CMakeLists.txt.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j2
(cd build && ctest --output-on-failure)
```

On devices with limited memory use `-j1`. The embedded drum data makes the
C++ translation units relatively large. The default build includes tests.
Keep them enabled for the PiPedal installation script.

CMake compiles the shared library and runs the `bundle_lv2` target. Building
only the `ochin_backing_track` target skips packaging. After changing a TTL,
MIDI or sample file, run the full build and tests again.

### Expected output

```text
build/ochin_backing_track.lv2/
├── manifest.ttl
├── plugin.ttl
├── ochin_backing_track.so
├── DRS-Kit-LICENSE.txt
├── patterns/
│   ├── bass/         6 styles × 4 MIDI loops
│   └── drums/        6 styles × 4 MIDI loops
└── samples/bass/
    ├── finger/       12 WAV files and documentation
    ├── pick/         13 WAV files and documentation
    └── upright/     224 WAV files and documentation
```

Keep these files together. The library uses the bundle path supplied by the
host to find the MIDI and all three bass banks, even when Bass Enable is off.

## Installation

Choose one method. Each installation declares the same plugin URI,
`urn:ochin:backing-track`. Multiple copies can make an LV2 host select an
older binary or outdated controls.

### PiPedal system service

The helper targets the Debian-style PiPedal installation with the
`pipedald` systemd service. It installs the complete bundle in
`/usr/lib/lv2/OchinBackingTrack.lv2`. This path matches the earlier
drum-only installation. The system service runs under its own account and
may not see plugins installed in your personal home directory.

Save your preset, turn down the monitor level and run from a local terminal

```sh
./scripts/install-pipedal.sh
```

Run the script as your usual user. It checks the metadata, renders test audio
offline, requests sudo credentials and stages the new bundle. If the previous
bundle exists, the script prints its backup path under `/usr/lib/ochin-stage.*`.
Keep this path for rollback. The script switches directories, restarts
PiPedal, checks the service and renders the installed bundle again.
It aborts if the alternative lowercase bundle name exists in /usr/lib/lv2.

If the final move fails, the helper attempts to restore the previous bundle.
A service or playback error after installation requires manual investigation.
To roll back, substitute the actual printed backup directory below. These
commands preserve the replacement in the same backup directory.

```sh
stage=/usr/lib/ochin-stage.REPLACE_ME
target=/usr/lib/lv2/OchinBackingTrack.lv2
sudo test -d "$stage/previous" &&
  sudo mv -T "$target" "$stage/replacement" &&
  sudo mv -T "$stage/previous" "$target" &&
  sudo systemctl restart pipedald
```

### Other LV2 hosts

For a host scanning ~/.lv2, install the entire bundle as the current user

```sh
mkdir -p "$HOME/.lv2"
cp -R build/ochin_backing_track.lv2 "$HOME/.lv2/"
```

Alternatively use CMake with a prefix scanned by the host

```sh
cmake --install build --prefix "$HOME/.local"
```

This installs under ~/.local/lib/lv2. Restart the host or rescan plugins.
CMake installation copies the last packaged build. It does not restart audio
services. To uninstall, move the chosen bundle outside the host's discovery
directories and rescan. Save any presets that depend on the plugin first.

## Controls

Ports 0–3 carry audio. Ports 4–22 and 25–26 are control inputs. The retired test
oscillator slots 5, 6 and 18 are hidden and ignored. Drum Pattern and the
retired Test Volume have exchanged indices 18 and 7 to keep the groups
contiguous. PiPedal stores control values by symbol. Recheck automation in
other hosts that store numeric indices. Update the binary and TTL together.
Ports 23–24 carry LV2 Atom messages for file selection and notifications.
Gain values are linear multipliers. A gain of 0.5 reduces
signal amplitude by roughly 6 dB. Toggles switch on at 0.5.

| Index | Symbol | Host label | Range | Default |
|---:|---|---|---|---:|
| 0 | in_l | Input L | Audio | — |
| 1 | in_r | Input R | Audio | — |
| 2 | out_l | Output L | Audio | — |
| 3 | out_r | Output R | Audio | — |
| 4 | dry_gain | Instrument Volume | 0–1 | 1 |
| 5–6 | test_enable, test_freq | Reserved | Hidden | — |
| 7 | drum_pattern | Drum Pattern | Original, Variation, MIDI File | Original |
| 8 | drum_enable | Drum Enable | Off/on | Off |
| 9 | drum_bpm | Tempo (BPM) | 40–240 | 100 |
| 10 | drum_volume | Drum Volume | 0–1 | 0.5 |
| 11 | drum_style | Drum Style | 0–5 | 0 |
| 12 | kick_volume | Kick Volume | 0–1 | 1 |
| 13 | snare_volume | Snare Volume | 0–1 | 1 |
| 14 | hihat_volume | Hi-Hat Volume | 0–1 | 1 |
| 15 | ride_volume | Ride Volume | 0–1 | 1 |
| 16 | bass_enable | Bass Enable | Off/on | Off |
| 17 | bass_volume | Bass Volume | 0–1 | 0.35 |
| 18 | test_gain | Reserved | Hidden | — |
| 19 | bass_style | Bass Style | 0–5 | Rock |
| 20 | bass_pattern | Bass Pattern | Original, Variation, MIDI File | Original |
| 21 | bass_instrument | Bass Instrument | Fingerstyle, Pick, Upright | Fingerstyle |
| 22 | bass_key | Bass Key | C–B (0–11) | E (4) |
| 23 | controlInput | Control Input | Atom Sequence | — |
| 24 | controlOutput | Control Output | Atom Sequence | — |
| 25 | factory_meter | Factory Meter | 11 time signatures | 4/4 |


Snare Volume also controls the rimclick. Hi-Hat Volume affects both open and
closed hats. Setting an instrument's volume to zero keeps its
sequencer running. Disabling it stops its voices immediately.

## Architecture

### Source map

| Location | Responsibility |
|---|---|
| [CMakeLists.txt](CMakeLists.txt) | C++ build, bundle assembly, installation and CTest |
| [manifest.ttl](manifest.ttl) | Plugin URI, binary and metadata discovery |
| [plugin.ttl](plugin.ttl) | Port order, types, defaults, ranges and style names |
| [src/plugin.cpp](src/plugin.cpp) | LV2 descriptor, instance state, drum patterns, routing and mix |
| [src/audio](src/audio/) | WAV decoders, playback voices, bass banks and mappings |
| [src/sequencer](src/sequencer/) | Clock, MIDI parsing, event generation and playback |
| [patterns](patterns/) | Factory drum and bass loops |
| [samples](samples/) | Drum WAVs, converted bass PCM and license documents |
| [tests](tests/) | Decoder tests and offline LV2 rendering |
| [scripts](scripts/) | PiPedal installation helper |

The plugin is a single C++ translation unit with header-defined components.
Historical .pre-drums snapshots are excluded from the build. The exported
lv2_descriptor function returns one descriptor at index zero.

### Signal flow and lifetime

```text
Stereo input -> Instrument Volume ------------------------+
Clock -> drum MIDI -> sample voices -> kit mixer ----------+-> stereo outputs
Clock -> bass events -> pitched sample voices -> bass gain-+
```

During instantiate, the plugin decodes the six embedded drum WAVs, loads all
bass assets, parses all factory loops and prepares a sample lookup table. Failure to
load any required resource prevents the entire instance from starting.
Each instance owns its banks. Multiple instances duplicate the PCM storage.

connect_port records host buffer pointers. run reads the controls once per
block and advances the clock per audio frame. The left and right inputs
retain their stereo separation. Each output sums its scaled input, drums and bass. The generated parts are centered. There is no master
limiter or gain smoothing. Leave headroom and avoid abrupt gain changes.
cleanup releases the instance and its resources.

### Timing

MusicalClock uses 480 pulses per quarter note (PPQN). Each audio frame
advances the position by `BPM * 480 / (60 * host_sample_rate)` ticks.
A 4/4 bar spans 1,920 ticks. At 48 kHz and 100 BPM each tick lasts 60 frames.
Changing tempo preserves the tick position.
Factory Meter sets the shared bar length for the built-in patterns.
When an imported clip is active, its MIDI time signature events take
precedence, including changes within a clip. The enabled custom drum file takes priority, followed by the
enabled custom bass file. If neither active MIDI file supplies a meter, the plugin uses 4/4.
BPM always counts quarter notes. A 3/8 bar lasts 720 ticks (0.9 seconds
at 100 BPM), while 6/8 lasts 1,440 ticks. MIDI tempo events are ignored.

Imported clips keep their note timing and repeat at the first shared
bar boundary at or after their end. If the parts use different meters,
the shorter phrase may have a trailing rest. Factory patterns are 4/4
phrases that restart each bar, so a shorter meter omits later attacks and
a longer meter repeats the beginning. For idiomatic accents in other
meters, use matching custom parts.

Both LoopTrack cursors advance even when one part is muted. Enabling it never replays earlier attacks.
Stopping both instruments resets the clock. Host playback
position, MIDI tempo changes and external MIDI clock do not drive this clock.

### Drum patterns and voices

The table gives zero-based step indices within each repeating bar.
Straight styles use eight steps of 240 ticks. Blues and Jazz use twelve
steps of 160 ticks. These are the Original loops under patterns/drums.
The Variations change kick placement and dynamics. The factory generator
in scripts/generate_patterns.py rewrites 47 individual loops and 24 combined files, preserving the original
Rock bass file. Run it only when intentionally rebuilding the factory set.

Supported General MIDI notes are 35/36 for kick, 37 for rimclick, 38/40
for snare, 42/44 for closed hat, 46 for open hat and 51/53/59 for ride.
Other percussion notes are skipped. A drum file must contain at least one
supported hit. Velocity scales each hit and note duration does not cut off
the one-shot sample.

| ID | Style | Kick | Snare or rim | Cymbals |
|---:|---|---|---|---|
| 0 | Rock | 0,4 | 2,6 | Closed hat every step |
| 1 | Pop | 0,4 | 2,6 | Closed hat 2,6 |
| 2 | Blues | 0,6 | 3,9 | Closed hat 0,2,3,5,6,8,9,11 |
| 3 | Half-time | 0 | 4 | Closed hat every step |
| 4 | Jazz | 0,6 | 3,9 | Ride 0,3,4,6,9,10 and open hat 10 |
| 5 | Bossa Nova | 0,4 | Rim 2,6 | Closed hat 0,2,4,6 and open hat 7 |

sample_player.hpp decodes mono PCM16 into normalized floats. Kick, snare
and closed hat each have one voice. Retriggering restarts that voice.
Ride, open hat and rimclick use rotating pools of 16, 4 and 2 voices.
Open and closed hats do not choke each other. The player advances by
48,000 divided by the host sample rate and interpolates adjacent samples.

### MIDI and bass playback

1. MidiFileLoader reads a file between 14 bytes and 16 MiB. MidiImporter
   supports Standard MIDI Files 0 and 1, PPQN timing, variable-length deltas,
   running status, tempo and meter meta events. It skips SysEx payloads.
2. Note On with velocity zero ends a note. The importer pairs notes by track,
   channel and pitch, closes held notes at track end where possible and
   sorts by start tick. Each picker filters paired files by channel.
3. MidiLoop normalizes times to 480 PPQN. LoopTrack maintains separate
   factory, pending and current custom data. The audio thread swaps prepared
   vectors at a bar boundary. See [midi_files.hpp](src/midi_files.hpp) for
   worker requests, Patch notifications and state save/restore.
4. The bass trigger transposes each pitch and shifts it by octaves until it
   fits the selected bank. A precomputed table resolves pitch, velocity
   layer and rotating take without searching the bank during playback.
5. BassEngine cycles through eight voices. Gain scales with velocity / 127.
   Playback increment is `(48000 / host_rate) * 2^((note - root) / 12)`.
   It uses linear interpolation and a roughly 30 ms release. A sample can
   end before its MIDI note because there is no sustain loop.

BassAsset owns signed 16-bit PCM. The bank holds stable sample addresses
through unique pointers. Upright rotates takes for each note and layer.

| Bank | Loader | MIDI range | WAV count | Mapping |
|---|---|---:|---:|---|
| Fingerstyle | BassFreePatsLoader | 26–45 | 12 | One velocity layer |
| Pick | BassFreePatsLoader | 26–46 | 13 | One velocity layer |
| Upright | BassMeatbassLoader | 12–65 | 224 | 14 zones × 4 velocity layers × 4 takes |

**Bass Key** is a chromatic offset from E. C means −4 semitones, E means
zero and B means +7. Octave folding preserves pitch class but may change
the contour near the edges of a bank. No scale or mode conversion is applied.

## Writing a bass pattern

The same timing rules apply to both parts. The original factory example
is [patterns/bass/rock/01.mid](patterns/bass/rock/01.mid).

- Export Standard MIDI File 0 or 1 using PPQN timing. A resolution of 480
  minimizes rounding. Other PPQN values are converted automatically.
  SMPTE timing, format 2 and empty clips are unsupported. The loader accepts at most 16 MiB, 65,536 parsed notes
  and 64 simultaneous supported attacks per normalized tick.
- For a bass-only file, every channel is treated as bass. For the original register on all banks,
  use notes 26–45. Other notes are folded into range by octaves. Use
  velocities 1–127 and give each note a positive duration.
- Set the end of the last track to the intended
  loop boundary, including the rest after the final note. One bar is 1,920
  ticks, two bars are 3,840. Incomplete bars are padded with silence. A longer empty track can extend the loop.
- The tempo metadata is parsed but the Tempo control sets playback speed.
  Program changes do not switch bass banks. Pitch bend, sustain pedal and
  controller automation are not reproduced.
- The supplied loop has eight attacks 240 ticks apart, each lasting 200 ticks.
  MIDI 60 is middle C in the following table.

| Start tick | 0 | 240 | 480 | 720 | 960 | 1200 | 1440 | 1680 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| MIDI note | 28 | 28 | 35 | 28 | 28 | 31 | 33 | 35 |
| Pitch | E1 | E1 | B1 | E1 | E1 | G1 | A1 | B1 |
| Velocity | 110 | 85 | 95 | 85 | 110 | 85 | 95 | 85 |

## Maintaining the samples

Drum sources are mono 48 kHz PCM16 WAVs in samples/. After replacing one,
regenerate the header and rebuild from the repository root

```sh
python3 embed_samples.py
cmake --build build -j2
(cd build && ctest --output-on-failure)
```

The embedding script writes six byte arrays to src/audio/embedded_samples.hpp.
Commit the WAV and generated header together. Running generate_samples.py
overwrites kick.wav, snare.wav and hihat.wav with synthesized sounds. It is
optional and does not create ride, open hat or rimclick samples.

The bass WAV loader requires mono PCM16 at exactly 48 kHz. CMake copies
samples/bass/freepats/converted/{finger,pick} and maps
samples/bass/meatbass/converted/upright_pcm16 to samples/bass/upright.
Keep the filenames and capitalization used by the loader tables. Names such
as F#.wav must be preserved. Upright filenames encode zone, velocity layer
and round-robin take, for example a0_vl1_rr1.wav. The loader uses C++
mapping tables rather than parsing SFZ definitions at runtime.

## Verification and troubleshooting

Run `python3 tests/test_midi_zip.py` to check the shared upload directory
and verify all 72 archived files against the factory MIDI sources.

The default build creates five CTest checks.

| Test | What it checks |
|---|---|
| meter | Both parts of all 24 combined files against their individual loops, 3/8 to 3/4 changes, loop restart and incomplete final bars |
| midi | Bar switching, instrument and key changes, Patch file loading, failed replacement and state round trip |
| samples | Decoding embedded kick, snare and closed hi-hat |
| metadata | Byte equality of the source and packaged plugin.ttl |
| playback | Loading the shared object, URI, dry path, six drum styles, bass, combined playback, second-bar output and silence after stopping |

The playback test renders 256-frame blocks at 44.1, 48 and 96 kHz without
opening an audio device. It checks finite output and signal presence. It
does not measure pitch accuracy, real-time deadlines, audio hardware latency
or the sound of the mix. Its second-bar check assumes the shipped pattern
has notes near the start of that bar.

To check the installed PiPedal bundle, run the following from the source root.
Keep the trailing slash on the bundle path.

```sh
systemctl is-active pipedald
cmp plugin.ttl /usr/lib/lv2/OchinBackingTrack.lv2/plugin.ttl
build/test_bundle /usr/lib/lv2/OchinBackingTrack.lv2/
journalctl -u pipedald -n 60 --no-pager
```

A successful cmp and playback check are silent. Use the exit status to
distinguish success from failure. The following checks cover common issues.

| Symptom | What to check |
|---|---|
| LV2 headers missing | Install lv2-dev, then configure CMake again. |
| Build compiler killed | Retry with -j1 and check free memory and disk space. |
| Plugin absent | Verify the service is running, the bundle is in the host search path and its files are readable by the service account. |
| Upload failed with “Unable to read body input stream” | Some PiPedal builds read small uploads before closing the temporary file. Try the ZIP helper above. The host fix is in PiPedal WebServer.cpp and is separate from this LV2 plugin. |
| Bass Enable missing | Check for stale plugin.ttl, a second copy of the URI or a cached host scan. The new bundle has 26 ports including the two Atom ports. |
| Instance fails to open | Inspect service logs. Confirm all 249 WAVs and 24 factory loops are present and readable. |
| Bass stays on Rock | Set Bass Style separately and choose a factory pattern. |
| No backing audio | Both instruments default to off. Check enable switches, gains, host bypass and output routing. |
| Distorted backing | Lower the levels and move the plugin after distortion effects. |
| Clicks when switching | Voices stop immediately on disable. Lower the part level before switching. |
| Wrong architecture | Compare the output of uname -m and file on the installed shared library. Rebuild for the target system. |

## Credits and licensing

The LV2 metadata declares the ISC license for the plugin. The sample
collections have their own terms. Retain the accompanying notices when
redistributing the bundle.

- **Drum samples provided by DrumGizmo.org**. DRSKit by Lars Muldjord and
  Bent Bisballe Nyeng, kit lent by Jes Eiler of DRSDrums, SFZ port by kinwie.
  See [the DRSKit CC BY 4.0 notice](samples/DRS-Kit-LICENSE.txt) for
  attribution and processing details. Include the credit above wherever
  other composition credits are shown.
- **FreePats FingerBassYR and PickedBassYR**. Yamaha RBX recordings by
  Andrea Biasior, with FreePats edits. See README.txt and LICENSE.txt in
  each installed electric bass bank for the CC0 dedication.
- **Meatbass**. Double bass played and mapped by Drogomir Smolken, recorded
  by Ludwik Zamenhof. See the [original notes](samples/bass/meatbass/readme.txt)
  and [CC0 dedication](samples/bass/meatbass/LICENSE).
