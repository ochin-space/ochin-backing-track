# Ochin Backing Track

Ochin Backing Track is a stereo LV2 plugin for practicing with a live instrument.
It mixes the input signal with a sampled drum kit and a looping electric bass
line. Both instruments follow one internal tempo. You can play either part on
its own or bring the other part in while the groove is running.

**Current scope.** Six drum styles, one Rock bass pattern, a Fingerstyle bass
sound and a sine-wave test generator. Changing Drum Style changes the drums
only. The plugin reads a MIDI file from its bundle. It has no live MIDI port,
host transport sync, chord recognition or custom graphical editor. The host
builds the controls from the LV2 metadata.

[First session](#first-session-in-pipedal) · [Build](#build-from-source) ·
[Install](#installation) · [Controls](#controls) · [Architecture](#architecture) ·
[Patterns](#writing-a-bass-pattern) · [Tests](#verification-and-troubleshooting)

## First session in PiPedal

1. Build and install the plugin as described below. Save your current preset
   before restarting PiPedal. Restarting briefly interrupts audio.
2. Reload the PiPedal interface. Add **Ochin Backing Track** to the pedalboard.
   For an undistorted backing track, place it after your instrument effects.
   Effects placed after this plugin process the entire mix.
3. Start with a low monitoring level. Leave **Instrument Volume** at 1 and
   **Test Tone** off. Play a few notes to check the input.
4. Select **Rock**, set **Tempo (BPM)** to 100 and enable **Drum Enable**.
   Expect a kick on beats 1 and 3 and a snare on beats 2 and 4.
5. Turn on **Bass Enable**. The bass joins at the next scheduled note.
   The one-bar riff takes 2.4 seconds at 100 BPM.
6. Adjust Drum Volume and Bass Volume independently. Set Instrument Volume
   to zero to hear the backing alone. Disable both parts to reset the clock.
   Enable both together from a saved preset to start at the first beat.
7. Save the settings in a PiPedal preset. The plugin has no internal preset
   browser. PiPedal stores the exposed control values.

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

Python 3 is only needed to regenerate drum sample data. The normal build uses
the checked-in header and converted bass files. No sample download, MIDI
library, SFZ player or Python package is required.

### Get the source

If you already have this checkout, open its root directory. For a fresh
checkout once the branch has been published, use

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
├── patterns/bass/rock/01.mid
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

The four audio ports carry floating-point samples. All remaining ports are
control inputs. Gain values are linear multipliers. A gain of 0.5 reduces
signal amplitude by roughly 6 dB. Toggles switch on at 0.5.

| Index | Symbol | Host label | Range | Default |
|---:|---|---|---|---:|
| 0 | in_l | Input L | Audio | — |
| 1 | in_r | Input R | Audio | — |
| 2 | out_l | Output L | Audio | — |
| 3 | out_r | Output R | Audio | — |
| 4 | dry_gain | Instrument Volume | 0–1 | 1 |
| 5 | test_enable | Test Tone | Off/on | Off |
| 6 | test_freq | Test Frequency | 100–1000 Hz | 440 |
| 7 | test_gain | Test Volume | 0–0.5 | 0.05 |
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

Snare Volume also controls the rimclick. Hi-Hat Volume affects both open and
closed hats. The test sine is independent of the musical clock. Lower Test
Volume before enabling it. Setting an instrument's volume to zero keeps its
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
| [patterns](patterns/) | Runtime bass MIDI file |
| [samples](samples/) | Drum WAVs, converted bass PCM and license documents |
| [tests](tests/) | Decoder tests and offline LV2 rendering |
| [scripts](scripts/) | PiPedal installation helper |

The plugin is a single C++ translation unit with header-defined components.
Historical .pre-drums snapshots are excluded from the build. The exported
lv2_descriptor function returns one descriptor at index zero.

### Signal flow and lifetime

```text
Stereo input -> Instrument Volume ------------------------+
Test oscillator -> Test Volume ---------------------------+
Clock -> drum grid -> sample voices -> kit mixer ----------+-> stereo outputs
Clock -> bass events -> pitched sample voices -> bass gain-+
```

During instantiate, the plugin decodes the six embedded drum WAVs, loads all
bass assets, parses the MIDI and resolves each note to a sample. Failure to
load any required resource prevents the entire instance from starting.
Each instance owns its banks. Multiple instances duplicate the PCM storage.

connect_port records host buffer pointers. run reads the controls once per
block and advances the clock per audio frame. The left and right inputs
retain their stereo separation. Each output sums its scaled input, the test
tone, drums and bass. The generated parts are centered. There is no master
limiter or gain smoothing. Leave headroom and avoid abrupt gain changes.
cleanup releases the instance and its resources.

### Timing

MusicalClock uses 480 pulses per quarter note (PPQN). Each audio frame
advances the position by `BPM * 480 / (60 * host_sample_rate)` ticks.
A 4/4 bar spans 1,920 ticks. At 48 kHz and 100 BPM each tick lasts 60 frames.
Changing tempo preserves the tick position. Switching drum style aligns to
the next step of the new grid and can take effect in the middle of a bar.

The first active instrument starts at zero. The second joins the current
position. BassEventSequencer seeks to the next attack and skips notes that
started earlier. Stopping both instruments resets the clock. Host playback
position, MIDI tempo changes and external MIDI clock do not drive this clock.

### Drum patterns and voices

The table gives zero-based step indices within each repeating bar.
Straight styles use eight steps of 240 ticks. Blues and Jazz use twelve
steps of 160 ticks. The patterns live in src/plugin.cpp.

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
   sorts by start tick. All tracks and channels contribute notes.
3. BassPattern retains notes, meter and duration. BassEventBuilder resolves
   each note against BassSampleBank using instrument, pitch and velocity.
   The plugin requires every note to resolve. Current transposition is zero.
4. BassEventSequencer uses the absolute tick to compute loop number and
   position. It sends each event with an absolute release tick to BassEngine.
5. BassEngine cycles through eight voices. Gain scales with velocity / 127.
   Playback increment is `(48000 / host_rate) * 2^((note - root) / 12)`.
   It uses linear interpolation and a roughly 30 ms release. A sample can
   end before its MIDI note because there is no sustain loop.

BassAsset owns signed 16-bit PCM. The bank holds stable sample addresses
through unique pointers. Prepared events refer directly to those samples.
Selection happens during preparation, so replaying a loop reuses its choices.

| Bank | Loader | MIDI range | WAV count | Mapping |
|---|---|---:|---:|---|
| Fingerstyle | BassFreePatsLoader | 26–45 | 12 | One velocity layer |
| Pick | BassFreePatsLoader | 26–46 | 13 | One velocity layer |
| Upright | BassMeatbassLoader | 12–65 | 224 | 14 zones × 4 velocity layers × 4 takes |

Only Fingerstyle is routed to the sequencer. Pick and Upright have no host
selector yet. BarPosition, BassTransposeController and BassEventBuffer
provide helpers for bar boundaries, delayed transposition and three event
buffers. The active plugin uses a fixed event vector. These helpers do not
provide live pattern switching or a key control in this build.

## Writing a bass pattern

The single runtime file is [patterns/bass/rock/01.mid](patterns/bass/rock/01.mid).
Keep a copy of the original before experimenting. Edit the source MIDI,
rebuild the bundle, run the tests and reinstall it. Reload the plugin instance
after replacement. Editing a file in build/ alone is temporary.

- Export a Standard MIDI File of type 0 or 1 at **480 PPQN**. SMPTE timing
  and type 2 are unsupported. Other PPQN values fail plugin initialization.
- Export only the bass part. Every note from every track and channel is
  treated as a bass note. Use MIDI note numbers 26 through 45 inclusive and
  velocities 1 through 127. Out-of-range notes can prevent loading.
- Use 4/4 to match the drums. Set the end of the last track to the intended
  loop boundary, including the rest after the final note. One bar is 1,920
  ticks, two bars are 3,840. A longer empty track also extends the loop.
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

The default build creates three CTest checks.

| Test | What it checks |
|---|---|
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
| Bass Enable missing | Check for stale plugin.ttl, a second copy of the URI or a cached host scan. Ports 16 and 17 must be present. |
| Instance fails to open | Inspect service logs. Confirm all 249 WAVs and the MIDI are present and readable. Check PPQN and note range. |
| Bass stays on Rock | This version contains one bass pattern. Drum Style selects only the drum groove. |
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
