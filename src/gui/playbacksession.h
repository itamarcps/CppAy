#pragma once
#include "engine.h"
#include <QByteArray>
#include <QVariantList>
#include <condition_variable>
#include <deque>
#include <map>
#include <mutex>
#include <thread>

// Producer owns the decoder and synth. GUI only consumes bounded PCM and
// snapshots; neither the audio device nor the GUI ever renders a full song.
class PlaybackSession {
public:
  struct Analysis {
    std::array<std::vector<float>, 6> scopes;
    double left = 0, right = 0;
  };
  const ay::Song song;
  const ay::Profile profile;
  const uint64_t frames;
  const int voiceCount;
  explicit PlaybackSession(ay::StreamRenderer, uint8_t muted = 0);
  ~PlaybackSession();
  PlaybackSession(const PlaybackSession &) = delete;
  bool ready() const;
  QString error() const;
  QByteArray take(size_t maxFrames);
  void seek(uint64_t frame);
  // Applies to blocks rendered after the call; queued audio is unchanged.
  void mute(uint8_t voices);
  Analysis analysis(uint64_t frame) const;
  QVariantList waveform() const;
  uint64_t bufferedFrames() const;

private:
  mutable std::mutex mutex;
  std::condition_variable changed;
  std::thread producer, indexer;
  // Exact engine states spread over the whole song, so any seek renders at
  // most one interval. Guarded separately: copies must not stall take().
  std::mutex checkpointMutex;
  std::map<uint64_t, ay::StreamRenderer> checkpoints;
  bool stopping = false;
  uint64_t generation = 0, requestedFrame = 0, activeGeneration = 0,
           queuedFrames = 0;
  size_t readOffset = 0;
  uint8_t muted = 0;
  QString failure;
  std::deque<std::shared_ptr<ay::AudioChunk>> queue, history;
  std::array<float, 256> overview{};
  void run(ay::StreamRenderer);
  void index(ay::StreamRenderer);
  bool halted() const;
};
