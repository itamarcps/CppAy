# Format and feature coverage

C++Ay shares one native engine between incremental playback, CLI rendering and
WAV export. It plays every native tracker format of AY_Emul; CPU-backed and
other AY_Emul formats and tools are not yet implemented.

| Area | Implemented | Remaining |
| --- | --- | --- |
| PT2/STC | Native compiled-module decoding; PT3 CLI conversion with per-interrupt validation | Relocated memory images; PT3 conversion size limits and original editable structures |
| Other trackers | PT1, STP, ASC/ASC0, SQT, PSC, FTC (1.08 retrigger included), FLS, GTR, FXM and PSM players, loaders and duration scans ported from AY_Emul 3.0 beta | Editable structures and conversion |
| PT3 | Native decoding, note/volume tables, tested effects and PT3.7 TurboSound | Broader real-world corpus validation |
| Logs | PSG versions 0–10, timing override precedence, YM3/YM3b | Other PSG variants and YM4–YM6 |
| Chip/output | AY/YM amplitude models, source mixer/filter/interpolation, qualified stereo PCM | Other chip/clock modes and full upstream timing matrix |
| Playback | Background streaming, pause/stop/seek, bounded checkpoints, three/six real voice taps, shuffle, song/playlist repeat, per-voice monitoring mutes | Subsong selection, device chooser, format loop points |
| Playlist | Embedded titles, duration, bulk native chooser, recursive folders, filter, multi-selection, drag reorder, sorting, M3U, remove/clear | AYL and richer folder inclusion modes |
| Export | Fresh-from-start WAV, cancellation, no overwrite, batch WAV, PT2/STC-to-PT3 and PSG/event CLI output | Broader conversion tools and optional adapters |
| UI | Compact retro desktop layout, grouped mixer, clipped independently triggered scopes | Broader DPI/accessibility/platform checks |
| Persistence | Atomic session checkpoints every ten seconds and on clean exit; crash/resume checks | Tray and shutdown integration beyond normal Qt lifecycle |
| Platforms | Linux x86-64 and MinGW Windows x64 builds; Wine qualification | Physical Windows hardware validation |

Playback prepares a 40 ms block and queues about 354 ms of PCM. Observer history
is bounded to two seconds, with at most 64 seek checkpoints. After loading, a
background pass skips through the song once and keeps evenly spaced checkpoints
of the complete chip, filter, interpolation and decoder state. Skipping runs
the chips and decoders exactly but produces no PCM, and filters only the ticks
the next sample reads: about 340 times faster than real time for a TurboSound
module. A seek restores the nearest checkpoint and skips the rest, typically
in under 20 ms; a seek ahead of the pass follows it as it advances. Playlist imports read metadata without synthesizing PCM. The seek-bar
overview is rendered once per loaded song in a background worker at 8 kHz
without the FIR, about 400 times faster than real time; it only draws peaks.

Scopes show real pre-pan voice samples. Each independently triggers on a rising
midpoint crossing using up to 100 ms of past samples, including low tones.
The displayed window is 20 ms; Canvas clipping and bounded vertical coordinates
keep it inside its panel. Noise and changes in pitch or envelope still change
its shape. Scope analysis does not alter stereo audio. Muting a voice removes
it from the live stereo mix from the next interrupt on, about 20 ms of audio
plus the queued buffer; its scope keeps showing it, and exports never apply
mutes.

The independently qualified defaults are YM2149F, 1,773,400 Hz, 50 Hz interrupts,
ABC gains 255/13, 170/170, 13/255, preamp 127 and the source's 49-tap FIR.
A private direct AY_Emul WAV reference matched all 2,457,879 stereo
frames at 48 kHz/16-bit without trimming, alignment or gain correction. This
qualifies that fixture/profile, not all upstream functionality. The original
export executable version and architecture are unknown. The music pair stays
local and is tested only when explicitly enabled.

Public independent checks validate fourteen synthetic source-oracle PCM/event
fixtures with immutable hashes. Integration checks exercise canonical streaming,
seek, independent/silent channels, scope triggering, bulk metadata import,
controller export and real ten-second crash checkpoints. See
[testing](docs/TESTING.md) and [reference provenance](reference/README.md).

## Unsupported features

CPU-backed AY/AYM, SNDH/68000/MFP/DMA,
YM4–6/digidrums/VTX and compressed containers, structural music search,
AYL/PLS/CUE and per-item/subsong overrides, subsong selection, audio-device
selection, tray integration and broader conversions are not implemented.
ZX50 and PSG2/BK are outside the current scope.

## Audio architecture

The loader (`pt3.cpp`/`legacy.cpp`/`logs.cpp`) produces ordered register events using integer
interrupt timing. `engine.cpp` implements AY/YM chip state, gain tables,
FIR/averager filtering, interpolation and signed stereo 16-bit PCM. With
interpolation, the FIR runs only for the two chip ticks each output sample
reads; integer arithmetic keeps the PCM identical to the source.
`StreamRenderer` supplies live `PlaybackSession` and `renderFile`, shared by
GUI WAV export and `aytool`. QtAudio applies logarithmic playback volume at the
device sink; exports and fidelity comparisons use canonical PCM.

See [audio fidelity](docs/FIDELITY.md) for measured scope and reproducibility.
