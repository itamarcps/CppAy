// PT1 routines ported from Sergey Bulba's AY_Emul 3.0 beta Players.pas.
#include "pt3.h"
#include "tables.h"
#include "tracker.h"
#include <algorithm>
#include <cmath>
namespace ay {
namespace {
struct Pt1 : Tracker {
  struct Channel {
    size_t address = 0, sample = 0, ornament = 0;
    int tone = 0, note = 0, volume = 15, amp = 0, skip = 0, count = 0;
    uint8_t smpPos = 0, smpLength = 0, smpLoop = 0;
    bool enabled = false, envelope = false;
  };
  std::vector<uint8_t> data;
  std::array<Channel, 3> channels;
  uint64_t tick = 0;
  int delay = 0, counter = 1, position = 0;
  int byte(size_t p) const {
    if (p >= data.size())
      throw std::runtime_error("Invalid PT1 offset");
    return data[p];
  }
  int word(size_t p) const { return byte(p) | (byte(p + 1) << 8); }
  std::unique_ptr<Tracker> clone() const override {
    return std::make_unique<Pt1>(*this);
  }
  uint64_t duration(uint64_t budget) const override {
    if (song.interrupts - tick >= budget)
      throw std::runtime_error("Tracker duration exceeds scan budget");
    return song.interrupts - tick;
  }
  explicit Pt1(std::vector<uint8_t> d) : data(std::move(d)) {
    song.format = "PT1";
    song.version = 1;
    if (data.size() < 100 || data.size() > 65536)
      throw std::runtime_error("Invalid PT1 size");
    if (!byte(1) || byte(2) >= byte(1))
      throw std::runtime_error("Invalid PT1 positions");
    delay = byte(0);
    song.title = text(data, 69, 30);
    for (auto &c : channels)
      c.ornament = word(35);
    patterns(0);
    auto scan = *this;
    int rows = 0;
    for (int pos = 0; pos < byte(1); ++pos) {
      scan.patterns(pos);
      while (scan.row(false)) {
        if (++rows > 16384)
          throw std::runtime_error("Invalid PT1 duration");
        song.interrupts += scan.delay;
        scan.writes.clear();
      }
    }
  }
  void patterns(int pos) {
    int p = word(67) + byte(99 + pos) * 6;
    for (int i = 0; i < 3; ++i)
      channels[i].address = word(p + 2 * i);
  }
  void interpret(Channel &c, bool playing) {
    auto next = [&] { return byte(c.address++); };
    for (;;) {
      int b = next();
      if (b < 0x60) {
        c.note = b;
        c.enabled = true;
        c.smpPos = 0;
        break;
      } else if (b < 0x70) {
        c.sample = word(3 + 2 * (b - 0x60));
        c.smpLength = byte(c.sample++);
        c.smpLoop = byte(c.sample++);
      } else if (b < 0x80)
        c.ornament = word(35 + 2 * (b - 0x70));
      else if (b == 0x80) {
        c.enabled = false;
        break;
      } else if (b == 0x81)
        c.envelope = false;
      else if (b < 0x90) {
        c.envelope = true;
        write(13, b - 0x81);
        regs[11] = next();
        regs[12] = next();
      } else if (b == 0x90)
        break;
      else if (b <= 0xa0)
        delay = b - 0x91;
      else if (b <= 0xb0)
        c.volume = b - 0xa1;
      else if (playing || b != 255)
        c.skip = b - 0xb1;
    }
    c.count = c.skip;
  }
  bool row(bool playing) {
    for (auto &c : channels) {
      c.count = s8(c.count - 1);
      if (c.count >= 0)
        continue;
      if (&c == &channels[0] && byte(c.address) == 255) {
        if (!playing)
          return false;
        if (++position == byte(1))
          position = byte(2);
        patterns(position);
      }
      interpret(c, playing);
    }
    return true;
  }
  bool frame() override {
    writes.clear();
    if (tick >= song.interrupts)
      return false;
    if (!--counter) {
      row(true);
      counter = delay ? delay : 256;
    }
    int mixer = 0;
    for (auto &c : channels) {
      if (c.enabled) {
        int n =
            std::min(int(uint8_t(c.note + byte(c.ornament + c.smpPos))), 95);
        size_t p = c.sample + 3 * c.smpPos;
        int b = byte(p), flags = byte(p + 1),
            off = ((b & 0xf0) << 4) + byte(p + 2);
        // PT1 raises this one entry of the Sound Tracker table by one.
        c.tone =
            (PT3NoteTable_ST[n] + (n == 46) + ((flags & 32) ? off : -off)) &
            4095;
        c.amp = int(std::nearbyint((c.volume * 17 + (c.volume > 7)) * (b & 15) /
                                   256.0)) |
                (c.envelope ? 16 : 0);
        if (flags & 128)
          mixer |= 64;
        else
          regs[6] = flags & 31;
        if (flags & 64)
          mixer |= 8;
        if (++c.smpPos == c.smpLength)
          c.smpPos = c.smpLoop;
      } else
        c.amp = 0;
      mixer >>= 1;
    }
    write(7, mixer);
    for (int i = 0; i < 3; ++i) {
      write(i * 2, channels[i].tone & 255);
      write(i * 2 + 1, channels[i].tone >> 8);
    }
    for (int i = 0; i < 3; ++i)
      write(8 + i, channels[i].amp);
    write(6, regs[6]);
    write(11, regs[11]);
    write(12, regs[12]);
    ++tick;
    return true;
  }
};
} // namespace
std::unique_ptr<Tracker> openPt1(std::vector<uint8_t> d) {
  return std::make_unique<Pt1>(std::move(d));
}
} // namespace ay
