# Changelog

## Unreleased

- Native PT2 and STC playback, metadata, folder import and file associations.
- Native PT1, STP, ASC, ASC0, SQT, PSC, FTC, FLS, GTR, FXM and PSM playback,
  ported from AY_Emul 3.0 beta, with independent reference fixtures for every
  format. FTC follows 3.0's envelope handling and supports the 1.08 retrigger.
- `aytool convert-pt3` for PT2/STC, with register-state validation, repeated
  pattern compression and safe destination handling.
- Independent reference fixtures and conversion/streaming regression tests.
- Playlist filter, multi-selection, drag-to-reorder and column sorting;
  total playlist time and correctly padded track numbers.
- Shuffle and playlist/song repeat modes.
- Click a voice scope to mute it, right-click to solo; exports are unaffected.
- Waveform seek bar with a full-song overview computed on load, hover time
  and seek-on-release; it replaces the separate position slider.
- Near-instant seeking: checkpoints spread over the whole song are prepared in
  the background after loading, instead of only where playback has been.
- Exact fast-forward in the engine, and a FIR that runs only for the ticks
  output samples read: playback and WAV export use about half the CPU, with
  identical PCM.
- Distinct loading, playing, paused, stopped and finished states; elapsed or
  remaining time; a slimmer header and larger small text.


## 0.1.0 — 2026-10-04

First public release.

- PT3/PT3.7 TurboSound, PSG 0–10 and YM3/YM3b playback.
- Compact playlists with native file/folder import, embedded titles, reordering
  and M3U support.
- Streaming audio, seeking, repeat, logarithmic volume and independent scopes.
- Chip/stereo/output mixer, WAV/batch export and overwrite protection.
- Automatic ten-second session checkpoints and playback restoration.
- Retro interface with custom window controls.
- Linux x86-64 and Windows x64 packages.
- Independent PCM/event comparison, reproducible audio reports and regression tests.

See [release notes](docs/RELEASE_NOTES.md) for downloads and platform limitations.
