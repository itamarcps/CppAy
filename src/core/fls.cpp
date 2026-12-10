// FLS routines ported from Sergey Bulba's AY_Emul 3.0 beta Players.pas.
#include "tables.h"
#include "tracker.h"
#include <algorithm>
namespace ay {
namespace {
struct Fls : Tracker {
  struct Channel {
    uint16_t address = 0, tone = 0;
    int sample = 0, ornament = 0;
    uint8_t smpPos = 0, smpLoop = 0, smpLength = 0, amp = 0, skip = 0, note = 0;
    int8_t count = 0, ticks = -1;
    bool envelope = false, useOrn = false;
  };
  std::vector<uint8_t> data;
  std::array<Channel, 3> channels{};
  int position = 0, positions = 0, samples = 0, ornaments = 0, delay = 0,
      counter = 1;
  int byte(int p) const {
    if (unsigned(p) >= data.size())
      throw std::runtime_error("FLS read outside module");
    return data[p];
  }
  int word(int p) const { return byte(p) | (byte(p + 1) << 8); }
  std::unique_ptr<Tracker> clone() const override {
    return std::make_unique<Fls>(*this);
  }
  explicit Fls(std::vector<uint8_t> d) : data(std::move(d)) {
    song.format = "FLS";
    song.version = 1;
    if (data.size() < 22 || data.size() > 65536)
      throw std::runtime_error("Invalid FLS size");
    int base = word(2) - 16;
    while (base >= 0 && !matchesBase(base))
      --base;
    if (base < 0)
      throw std::runtime_error("Unknown FLS load address");
    positions = word(0) - base;
    samples = word(4) - base;
    ornaments = word(2) - base;
    if ((samples & 1) || positions < samples || ((positions - samples) & 3))
      throw std::runtime_error("Invalid FLS tables");
    delay = byte(positions);
    // The sample directory interleaves loop/length pairs and pointers.
    auto relocate = [&](int p) {
      uint16_t offset = word(p) - base;
      data[p] = uint8_t(offset);
      data[p + 1] = offset >> 8;
    };
    for (int p = 0; p < samples; p += 2)
      relocate(p);
    for (int p = samples + 2; p < positions; p += 4)
      relocate(p);
    if (!delay || !byte(positions + 1))
      throw std::runtime_error("Invalid FLS positions or tempo");
    patterns();
  }
  bool matchesBase(int base) const {
    int size = int(data.size()), p = word(4) + 2 - base;
    if (p < 8 || p + 1 >= size)
      return false;
    int s = word(p) - base, o = word(p - 4) - base;
    if (s < 8 || s >= size || o < 6 || o >= size || s - o != 32)
      return false;
    int a = word(6) - base, b = word(8) - base;
    if (b <= 21 || b >= size || a <= 20 || a >= size || byte(a - 1) != 0)
      return false;
    while (a < size && byte(a) != 255) {
      while (a < size) {
        int v = byte(a++);
        if (v < 0x60 || v == 0x80 || v == 0x81)
          break;
        if (v >= 0x82 && v <= 0x8e)
          ++a;
      }
    }
    return a + 1 == b;
  }
  void patterns() {
    int id = byte(positions + position + 1);
    for (int i = 0; i < 3; ++i)
      channels[i].address = word(6 * id + 2 * i);
  }
  void interpret(Channel &c) {
    for (int i = 0; i < 65536; ++i) {
      int b = byte(c.address++);
      if (b < 0x60) {
        c.note = b;
        c.smpPos = 0;
        c.ticks = 32;
        break;
      }
      if (b < 0x70) {
        int p = samples + 4 * (b - 0x60);
        c.smpLoop = byte(p);
        c.smpLength = byte(p + 1);
        c.sample = word(p + 2);
      } else if (b == 0x70)
        c.useOrn = c.envelope = false;
      else if (b < 0x80) {
        c.ornament = word(ornaments + 2 * (b - 0x71));
        c.useOrn = true;
        c.envelope = false;
      } else if (b == 0x80 || b == 0x81) {
        if (b == 0x80)
          c.ticks = -1;
        break;
      } else if (b <= 0x8e) {
        write(13, b - 0x80);
        regs[11] = byte(c.address++);
        c.envelope = true;
        c.useOrn = false;
      } else
        c.skip = b - 0xa1;
      if (i == 65535)
        throw std::runtime_error("Nonterminating FLS row");
    }
    c.count = c.skip;
  }
  void change(Channel &c, int &mixer) {
    c.amp = 0;
    if (c.ticks < 0)
      return;
    if (!--c.ticks) {
      if (!c.smpLoop) {
        c.ticks = -1;
        return;
      }
      c.ticks = c.smpLength;
      c.smpPos = c.smpLoop - 1;
    }
    int p = c.sample + 3 * c.smpPos, b0 = byte(p), b1 = byte(p + 1);
    c.amp = (b0 & 15) | (c.envelope ? 16 : 0);
    if (b1 & 128)
      mixer |= 64;
    else
      regs[6] = b1 & 31;
    if (b1 & 64)
      mixer |= 8;
    int n = uint8_t(c.note + (c.useOrn ? byte(c.ornament + c.smpPos) : 0));
    int offset = ((b0 & 0xf0) << 4) + byte(p + 2);
    c.tone = (stNotes[std::min(n, 95)] + ((b1 & 32) ? offset : -offset)) & 4095;
    c.smpPos = (c.smpPos + 1) & 31;
  }
  bool frame() override {
    writes.clear();
    if (!--counter) {
      counter = delay;
      for (int i = 0; i < 3; ++i) {
        auto &c = channels[i];
        if (--c.count >= 0)
          continue;
        if (!i && byte(c.address) == 255) {
          if (!byte(positions + (++position) + 1))
            return false;
          patterns();
        }
        interpret(c);
      }
    }
    int mixer = 0;
    for (auto &c : channels) {
      change(c, mixer);
      mixer >>= 1;
    }
    write(7, mixer);
    for (int i = 0; i < 3; ++i) {
      write(2 * i, channels[i].tone & 255);
      write(2 * i + 1, (channels[i].tone >> 8) & 15);
    }
    for (int i = 0; i < 3; ++i)
      write(8 + i, channels[i].amp);
    write(6, regs[6]);
    write(11, regs[11]);
    write(12, regs[12]);
    ++song.interrupts;
    return true;
  }
};
} // namespace
std::unique_ptr<Tracker> openFls(std::vector<uint8_t> d) {
  return std::make_unique<Fls>(std::move(d));
}
} // namespace ay
