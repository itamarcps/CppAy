#include "engine.h"
#include "pt3.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <future>
#include <iostream>
#include <stdexcept>
#include <tuple>
#define REQUIRE(x)                                                             \
  do {                                                                         \
    if (!(x))                                                                  \
      throw std::runtime_error("Failed: " #x);                                 \
  } while (false)
int main(int argc, char **argv) {
  try {
    REQUIRE(argc == 2);
    auto path = std::filesystem::path(argv[1]);
    auto golden = ay::renderFile(path, {}, {}, true);
    REQUIRE(golden.pcm.size() == 4915758);
    REQUIRE(golden.song.interrupts == 2560);
    REQUIRE(!golden.events.empty());
    auto second =
        std::async(std::launch::async, [&] { return ay::renderFile(path); });
    auto first = ay::renderFile(path);
    REQUIRE(first.pcm == golden.pcm);
    REQUIRE(second.get().pcm == golden.pcm);
    // Exercise actual incremental synthesis, including odd/single-frame reads,
    // observer taps and mid-interrupt checkpoint copies, against canonical PCM.
    ay::StreamRenderer stream(path, {}, true, true);
    REQUIRE(stream.totalFrames() == golden.pcm.size() / 2);
    std::vector<int16_t> consumed;
    std::vector<ay::Event> streamedEvents;
    size_t turn = 0;
    const std::array<size_t, 8> chunks = {1, 3, 17, 511, 48000, 4093, 73, 8192};
    bool voicesDiffer = false;
    while (stream.position() < stream.totalFrames()) {
      auto block = stream.read(chunks[turn++ % chunks.size()]);
      REQUIRE(block.voices.size() == block.pcm.size() / 2);
      for (auto voices : block.voices)
        if (voices[0] != voices[1] || voices[1] != voices[2])
          voicesDiffer = true;
      consumed.insert(consumed.end(), block.pcm.begin(), block.pcm.end());
      streamedEvents.insert(streamedEvents.end(), block.events.begin(),
                            block.events.end());
      if (turn == 4) {
        ay::StreamRenderer checkpoint(stream);
        auto a = checkpoint.read(1237);
        ay::StreamRenderer again(stream);
        auto b = again.read(1237);
        REQUIRE(a.pcm == b.pcm);
        REQUIRE(a.voices == b.voices);
      }
    }
    REQUIRE(consumed == golden.pcm);
    REQUIRE(streamedEvents == golden.events);
    // Skipping must leave exactly the state reading would: the PCM and voice
    // taps that follow match a straight read for every output mode. A tone
    // flipping on every chip tick makes any unfiltered tick visible.
    auto buzz = std::filesystem::temp_directory_path() / "cppay-buzz.psg";
    {
      std::ofstream f(buzz, std::ios::binary);
      f.write("PSG\x1a\x0a\x32", 6);
      f.write(std::string(10, '\0').data(), 10);
      f.write("\x00\x01\x01\x00\x07\x3e\x08\x0f\x02\x05\x09\x0c", 12);
      f << std::string(600, '\xff');
      REQUIRE(f);
    }
    for (const auto &song : {path, buzz})
    for (auto [rate, filter, ym] : std::array<std::tuple<int, int, bool>, 6>{
             {{48000, 1, true},
              {44100, 1, false},
              {22050, 1, true},
              {96000, 1, true},
              {48000, 0, true},
              {192000, 1, true}}}) {
      ay::Profile profile;
      profile.rate = rate;
      profile.filter = filter;
      profile.ym = ym;
      ay::StreamRenderer straight(song, profile, false, true);
      auto whole = straight.read(rate * 12);
      for (size_t at : {size_t(0), size_t(1), size_t(959), size_t(960),
                        size_t(rate / 3), size_t(rate * 7 + 13),
                        size_t(rate * 11)}) {
        ay::StreamRenderer skipped(song, profile, false, true);
        skipped.read(at % 7);
        skipped.skip(at - at % 7);
        REQUIRE(skipped.position() == at);
        auto after = skipped.read(rate / 2);
        REQUIRE(after.pcm.size() == size_t(rate / 2) * 2);
        REQUIRE(std::equal(after.pcm.begin(), after.pcm.end(),
                           whole.pcm.begin() + at * 2));
        REQUIRE(std::equal(after.voices.begin(), after.voices.end(),
                           whole.voices.begin() + at));
      }
      // Every target across two interrupts from several starting points, so
      // each run lands exactly on a boundary after a skipped interrupt. Above
      // ~111 kHz samples fall due on consecutive ticks; that rate gets the
      // most starting points. Decoders run the same either way, so the tone
      // that shows every filter tick is enough here.
      for (int second = 1; song == buzz && second < (rate > 110000 ? 4 : 2);
           ++second) {
        ay::StreamRenderer base(song, profile, false, true);
        const size_t start = rate * second + second * 37;
        base.read(start);
        for (size_t k = 0; k < size_t(rate / 25 + 4); ++k) {
          ay::StreamRenderer skipped(base);
          skipped.skip(k);
          auto after = skipped.read(2);
          REQUIRE(after.pcm.size() == 4);
          REQUIRE(std::equal(after.pcm.begin(), after.pcm.end(),
                             whole.pcm.begin() + (start + k) * 2));
          REQUIRE(std::equal(after.voices.begin(), after.voices.end(),
                             whole.voices.begin() + start + k));
        }
      }
    }
    std::filesystem::remove(buzz);
    REQUIRE(voicesDiffer);
    bool cancelled = false;
    try {
      ay::renderFile(path, {}, [](double) { return false; });
    } catch (const std::exception &e) {
      cancelled = std::string(e.what()) == "Cancelled";
    }
    REQUIRE(cancelled);
    auto bytes = ay::readFile(path);
    for (size_t n :
         {size_t(0), size_t(10), size_t(100), size_t(201), size_t(300)}) {
      bool rejected = false;
      try {
        ay::Pt3 p(std::vector<uint8_t>(bytes.begin(), bytes.begin() + n));
        while (p.frame()) {
        };
      } catch (...) {
        rejected = true;
      }
      REQUIRE(rejected);
    }
    auto corrupt = bytes;
    corrupt[100] = 0;
    bool rejected = false;
    try {
      ay::Pt3 p(corrupt);
    } catch (...) {
      rejected = true;
    }
    REQUIRE(rejected);
    corrupt = bytes;
    corrupt[103] = 255;
    corrupt[104] = 255;
    rejected = false;
    try {
      ay::Pt3 p(corrupt);
    } catch (...) {
      rejected = true;
    }
    REQUIRE(rejected);
    ay::Profile p;
    p.rate = 7999;
    rejected = false;
    try {
      p.validate();
    } catch (...) {
      rejected = true;
    }
    REQUIRE(rejected);
    p = {};
    p.preamp = 0;
    auto silence = ay::renderFile(path, p);
    REQUIRE(std::all_of(silence.pcm.begin(), silence.pcm.end(),
                        [](auto v) { return v == 0; }));
    p = {};
    p.filter = 0;
    auto noFilter = ay::renderFile(path, p);
    REQUIRE(noFilter.pcm.size() == first.pcm.size());
    REQUIRE(noFilter.pcm != first.pcm);
    std::cout << "Core: deterministic/concurrent rendering, canonical PCM "
                 "consumption, cancellation, bounds, profile validation and "
                 "silence passed\n";
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
