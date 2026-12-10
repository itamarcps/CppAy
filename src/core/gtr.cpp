// GTR routines ported from Sergey Bulba's AY_Emul 3.0 beta Players.pas.
#include "tables.h"
#include "tracker.h"
#include <algorithm>
namespace ay {
namespace {
struct Gtr : Tracker {
  struct Channel {
    uint16_t address = 0, tone = 0;
    int sample = 0, ornament = 0;
    uint8_t smpPos = 0, smpLoop = 0, smpLength = 4, ornPos = 0, ornLoop = 0,
            ornLength = 1, volume = 0, note = 0, amp = 0;
    int8_t count = 0;
    bool enabled = true, envelope = false;
  };
  std::vector<uint8_t> data;
  std::array<Channel, 3> channels{};
  int position = 0, counter = 1;
  int byte(int p) const {
    if (unsigned(p) >= data.size())
      throw std::runtime_error("GTR read outside module");
    return data[p];
  }
  int word(int p) const { return byte(p) | (byte(p + 1) << 8); }
  std::unique_ptr<Tracker> clone() const override {
    return std::make_unique<Gtr>(*this);
  }
  explicit Gtr(std::vector<uint8_t> d) : data(std::move(d)) {
    song.format = "GTR";
    if (data.size() < 296 || data.size() > 65536)
      throw std::runtime_error("Invalid GTR size");
    song.version = byte(4);
    int base = word(5);
    if (!byte(0) || !byte(293) || byte(294) >= byte(293))
      throw std::runtime_error("Invalid GTR positions or tempo");
    byte(294 + byte(293));
    data[5] = data[6] = 0;
    for (int p = 39; p < 293; p += 2) {
      int offset = word(p) - base;
      if (offset < 0)
        throw std::runtime_error("Invalid GTR relocation");
      data[p] = uint8_t(offset);
      data[p + 1] = offset >> 8;
    }
    for (auto &c : channels)
      c.sample = c.ornament = 65532;
    song.title = text(data, 7, 32);
    patterns();
  }
  void patterns() {
    int id = byte(295 + position) / 6;
    if (id >= 32)
      throw std::runtime_error("Invalid GTR pattern");
    for (int i = 0; i < 3; ++i)
      channels[i].address = word(101 + 6 * id + 2 * i);
  }
  void interpret(Channel &c) {
    c.count = 0;
    for (int i = 0; i < 65536; ++i) {
      int b = byte(c.address++);
      if (b < 0x60) {
        c.note = b;
        c.smpPos = c.ornPos = 0;
        c.enabled = true;
        return;
      }
      if (b < 0x70) {
        int p = word(39 + 2 * (b - 0x60));
        c.smpLoop = byte(p);
        c.smpLength = byte(p + 1);
        c.sample = p + 2;
      } else if (b < 0x80) {
        int p = word(69 + 2 * (b - 0x70));
        c.ornLoop = byte(p);
        c.ornLength = byte(p + 1);
        c.ornament = p + 2;
        c.ornPos = 0;
        if (song.version != 16)
          c.envelope = false;
      } else if (b < 0xc0)
        c.count = b - 0x80;
      else if (b < 0xd0) {
        write(13, b - 0xc0);
        regs[11] = byte(c.address++);
        c.envelope = true;
      } else if (b < 0xe0)
        return;
      else if (b == 0xe0) {
        c.enabled = false;
        if (song.version != 16)
          return;
      } else if (b < 0xf0)
        c.volume = 0xef - b;
    }
    throw std::runtime_error("Nonterminating GTR row");
  }
  // The initial silent instrument occupies the last four bytes of AY_Emul RAM.
  int instrument(int p) const {
    if (p >= 65532 && p < 65536 && size_t(p) >= data.size())
      return 0;
    return byte(p);
  }
  bool frame() override {
    writes.clear();
    if (!--counter) {
      counter = byte(0);
      for (int i = 0; i < 3; ++i) {
        auto &c = channels[i];
        if (--c.count >= 0)
          continue;
        while (i == 0 && byte(c.address) == 255) {
          if (++position >= byte(293))
            return false;
          patterns();
        }
        interpret(c);
      }
    }
    int mixer = 0;
    regs[6] = 0;
    for (auto &c : channels) {
      if (c.enabled) {
        int n = std::min(
            int(uint8_t(c.note + instrument(c.ornament + c.ornPos))), 95);
        if (++c.ornPos == c.ornLength)
          c.ornPos = c.ornLoop;
        int p = c.sample + c.smpPos, b = instrument(p + 1);
        c.tone = (PT3NoteTable_ST[n] + instrument(p + 2) +
                  (instrument(p + 3) << 8)) &
                 4095;
        regs[6] |= b & 31;
        c.amp = std::max(0, int(int8_t(instrument(p) - c.volume))) & 15;
        if ((b & 128) && c.envelope)
          c.amp |= 16;
        if (b & 64)
          mixer |= 64;
        if (b & 32)
          mixer |= 8;
        c.smpPos += 4;
        if (c.smpPos == c.smpLength)
          c.smpPos = c.smpLoop;
      } else {
        c.amp = 0;
        mixer |= 72;
      }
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
std::unique_ptr<Tracker> openGtr(std::vector<uint8_t> d) {
  return std::make_unique<Gtr>(std::move(d));
}
} // namespace ay
