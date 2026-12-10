// STP routines ported from Sergey Bulba's AY_Emul 3.0 beta Players.pas.
#include "pt3.h"
#include "tables.h"
#include "tracker.h"
#include <algorithm>
#include <string_view>
namespace ay {
namespace {
struct Stp : Tracker {
  struct Channel {
    size_t address = 0, sample = 0, ornament = 0;
    uint8_t smpPos = 0, smpLoop = 0, smpLength = 0, ornPos = 0, ornLoop = 0,
            ornLength = 0;
    int tone = 0, note = 0, amp = 0, volume = 0, skip = 0, count = 0, slide = 0,
        step = 0;
    bool enabled = false, envelope = false;
  };
  std::vector<uint8_t> data;
  std::array<Channel, 3> channels;
  uint64_t tick = 0;
  int position = 0, positions = 0, transpose = 0, counter = 1;
  int byte(size_t p) const {
    if (p >= data.size())
      throw std::runtime_error("Invalid STP offset");
    return data[p];
  }
  int word(size_t p) const { return byte(p) | (byte(p + 1) << 8); }
  std::unique_ptr<Tracker> clone() const override {
    return std::make_unique<Stp>(*this);
  }
  uint64_t duration(uint64_t budget) const override {
    if (song.interrupts - tick >= budget)
      throw std::runtime_error("Tracker duration exceeds scan budget");
    return song.interrupts - tick;
  }
  explicit Stp(std::vector<uint8_t> d) : data(std::move(d)) {
    song.format = "STP";
    song.version = 1;
    if (data.size() < 10 || data.size() > 65536)
      throw std::runtime_error("Invalid STP size");
    constexpr std::string_view tag = "KSA SOFTWARE COMPILATION OF ";
    bool tagged = data.size() >= 63 &&
                  std::equal(tag.begin(), tag.end(), data.begin() + 10);
    int table = word(3), base = word(table) - (tagged ? 63 : 10);
    if (base < 0)
      throw std::runtime_error("Invalid STP load address");
    int words = (int(data.size()) - table) / 2;
    if (words > 255)
      throw std::runtime_error("Invalid STP pointer table");
    data[9] = uint8_t(words);
    for (int i = 0; i < words; ++i) {
      int p = table + 2 * i, v = word(p) - base;
      if (v < 0)
        throw std::runtime_error("Invalid STP pointer");
      data[p] = uint8_t(v);
      data[p + 1] = uint8_t(v >> 8);
    }
    if (tagged)
      song.title = text(data, 38, 25);
    positions = byte(word(1));
    if (!positions || byte(word(1) + 1) >= positions)
      throw std::runtime_error("Invalid STP positions");
    int rows = 1;
    for (int pos = 0; pos < positions; ++pos) {
      patterns(pos);
      size_t p = channels[0].address;
      for (int b; (b = byte(p++)) != 0;) {
        if (b <= 0x60 || (b >= 0xd0 && b <= 0xef))
          song.interrupts += rows * byte(0);
        else if (b >= 0x80 && b <= 0xbf)
          rows = b - 0x7f;
        else if ((b >= 0xc0 && b <= 0xcf) || b == 0xf0)
          ++p; // GetTimeSTP skips a parameter even for C0.
      }
    }
    patterns(0);
    for (auto &c : channels) {
      sample(c, 0);
      ornament(c, 0);
    }
  }
  void patterns(int pos) {
    int p = word(1) + 2 + 2 * pos;
    transpose = byte(p + 1);
    for (int i = 0; i < 3; ++i)
      channels[i].address = word(word(3) + byte(p) + 2 * i);
  }
  void sample(Channel &c, int n) {
    c.sample = word(word(7) + 2 * n);
    c.smpLoop = byte(c.sample++);
    c.smpLength = byte(c.sample++);
  }
  void ornament(Channel &c, int n) {
    c.ornament = word(word(5) + 2 * n);
    c.ornLoop = byte(c.ornament++);
    c.ornLength = byte(c.ornament++);
    c.envelope = false;
    c.step = 0;
  }
  void interpret(Channel &c) {
    auto next = [&] { return byte(c.address++); };
    for (;;) {
      int b = next();
      if (!b)
        continue;
      if (b <= 0x60) {
        c.note = b - 1;
        c.smpPos = c.ornPos = 0;
        c.slide = 0;
        c.enabled = true;
        break;
      } else if (b < 0x70)
        sample(c, b - 0x61);
      else if (b < 0x80)
        ornament(c, b - 0x70);
      else if (b < 0xc0)
        c.skip = b - 0x80;
      else if (b < 0xd0) {
        if (b != 0xc0) {
          write(13, b - 0xc0);
          regs[11] = next();
        }
        c.envelope = true;
        c.ornLoop = c.step = 0;
        c.ornLength = 1;
      } else if (b < 0xf0) {
        if (b < 0xe0)
          c.enabled = false;
        break;
      } else if (b == 0xf0)
        c.step = s8(next());
      else
        c.volume = b - 0xf1;
    }
    c.count = c.skip;
  }
  bool frame() override {
    writes.clear();
    if (tick >= song.interrupts)
      return false;
    if (!--counter) {
      counter = byte(0);
      for (auto &c : channels) {
        if (--c.count >= 0)
          continue;
        if (&c == &channels[0] && !byte(c.address)) {
          if (++position == positions)
            position = byte(word(1) + 1);
          patterns(position);
        }
        interpret(c);
      }
    }
    int mixer = 0;
    for (auto &c : channels) {
      if (c.enabled) {
        c.slide = s16(c.slide + c.step);
        int n = uint8_t(c.note + transpose +
                        (c.envelope ? 0 : byte(c.ornament + c.ornPos)));
        size_t p = c.sample + c.smpPos * 4;
        int b = byte(p), flags = byte(p + 1);
        c.tone = (stNotes[std::min(n, 95)] + c.slide + word(p + 2)) & 4095;
        c.amp = std::max((b & 15) - c.volume, 0) |
                ((flags & 1) && c.envelope ? 16 : 0);
        mixer |= (b >> 1) & 0x48;
        if (!(b & 128))
          regs[6] = (flags >> 1) & 31;
        if (++c.ornPos >= c.ornLength)
          c.ornPos = c.ornLoop;
        if (++c.smpPos >= c.smpLength) {
          c.smpPos = c.smpLoop;
          if (s8(c.smpLoop) < 0)
            c.enabled = false;
        }
      } else {
        mixer |= 0x48;
        c.amp = 0;
      }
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
std::unique_ptr<Tracker> openStp(std::vector<uint8_t> d) {
  return std::make_unique<Stp>(std::move(d));
}
} // namespace ay
