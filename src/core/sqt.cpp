// SQT routines ported from Sergey Bulba's AY_Emul 3.0 beta Players.pas.
#include "pt3.h"
#include "tracker.h"
#include <algorithm>
namespace ay {
namespace {
constexpr int notes[] = {
    0xd5d, 0xc9c, 0xbe7, 0xb3c, 0xa9b, 0xa02, 0x973, 0x8eb, 0x86b, 0x7f2, 0x780,
    0x714, 0x6ae, 0x64e, 0x5f4, 0x59e, 0x54f, 0x501, 0x4b9, 0x475, 0x435, 0x3f9,
    0x3c0, 0x38a, 0x357, 0x327, 0x2fa, 0x2cf, 0x2a7, 0x281, 0x25d, 0x23b, 0x21b,
    0x1fc, 0x1e0, 0x1c5, 0x1ac, 0x194, 0x17d, 0x168, 0x153, 0x140, 0x12e, 0x11d,
    0x10d, 0xfe,  0xf0,  0xe2,  0xd6,  0xca,  0xbe,  0xb4,  0xaa,  0xa0,  0x97,
    0x8f,  0x87,  0x7f,  0x78,  0x71,  0x6b,  0x65,  0x5f,  0x5a,  0x55,  0x50,
    0x4c,  0x47,  0x43,  0x40,  0x3c,  0x39,  0x35,  0x32,  0x30,  0x2d,  0x2a,
    0x28,  0x26,  0x24,  0x22,  0x20,  0x1e,  0x1c,  0x1b,  0x19,  0x18,  0x16,
    0x15,  0x14,  0x13,  0x12,  0x11,  0x10,  0xf,   0xe};
struct Sqt : Tracker {
  struct Channel {
    size_t address = 0, previous = 0;
    uint16_t sample = 0, smpPos = 0, ornament = 0, ornPos = 0;
    int note = 0, tone = 0, volume = 0, amp = 0, transpose = 0, skip = 0,
        smpTicks = 0, ornTicks = 0, slide = 0, step = 0;
    bool enabled = false, envelope = false, ornamentOn = false, gliss = false,
         mix = false, commands = false, repeat = false;
  };
  std::vector<uint8_t> data;
  std::array<Channel, 3> channels;
  uint64_t tick = 0;
  int delay = 1, counter = 1, lines = 1, position = 0;
  int byte(size_t p) const {
    if (p >= data.size())
      throw std::runtime_error("Invalid SQT offset");
    return data[p];
  }
  int word(size_t p) const { return byte(p) | (byte(p + 1) << 8); }
  std::unique_ptr<Tracker> clone() const override {
    return std::make_unique<Sqt>(*this);
  }
  uint64_t duration(uint64_t budget) const override {
    if (song.interrupts - tick >= budget)
      throw std::runtime_error("Tracker duration exceeds scan budget");
    return song.interrupts - tick;
  }
  explicit Sqt(std::vector<uint8_t> d) : data(std::move(d)) {
    song.format = "SQT";
    song.version = 1;
    if (data.size() < 17 || data.size() > 65536)
      throw std::runtime_error("Invalid SQT size");
    int base = word(2) - 10, highest = 0;
    if (base < 0)
      throw std::runtime_error("Invalid SQT load address");
    int first = word(8) - base, loop = word(10) - base, p = first;
    for (; byte(p); p += 7)
      for (int i = 0; i < 3; ++i)
        highest = std::max(highest, byte(p + i * 2) & 127);
    if (loop < first || loop >= p || (loop - first) % 7)
      throw std::runtime_error("Invalid SQT loop");
    int end = word(6) - base + highest * 2;
    if (end < 2 || end >= 65534)
      throw std::runtime_error("Invalid SQT pointer table");
    for (int p = 2; p <= end; p += 2) {
      int v = word(p) - base;
      if (v < 0)
        throw std::runtime_error("Invalid SQT pointer");
      data[p] = uint8_t(v);
      data[p + 1] = uint8_t(v >> 8);
    }
    position = word(8);
    auto scan = *this;
    while (byte(scan.position)) {
      scan.patterns(false);
      for (int i = 0; i < scan.lines; ++i) {
        scan.row();
        song.interrupts += scan.delay;
        scan.writes.clear();
      }
    }
  }
  void patterns(bool playing) {
    for (int i = 2; i >= 0; --i) {
      if (playing && !byte(position))
        position = word(10);
      auto &c = channels[i];
      int b = byte(position++), v = byte(position++);
      c.commands = b & 128;
      c.address = word(word(6) + (b & 127) * 2);
      if (i == 2)
        lines = byte(c.address);
      ++c.address;
      c.volume = v & 15;
      int t = v >> 4;
      c.transpose = t < 9 ? t : 8 - t;
      c.skip = 0;
    }
    delay = byte(position++);
    counter = delay;
  }
  void sample(Channel &c, int n) {
    c.envelope = c.ornamentOn = c.gliss = false;
    c.enabled = c.mix = true;
    c.sample = word(word(2) + 2 * n);
    c.smpPos = c.sample + 2;
    c.smpTicks = 32;
  }
  void effect(Channel &c, int cmd, int v) {
    switch (cmd) {
    case 1:
    case 2:
      if (c.commands)
        c.volume = ((cmd == 2 ? c.volume : 0) + v) & 15;
      break;
    case 3:
    case 4:
      if (c.commands)
        for (auto &ch : channels)
          ch.volume = cmd == 3 ? v : (ch.volume + v) & 15;
      break;
    case 5:
    case 6:
      if (c.commands) {
        delay = ((cmd == 6 ? counter : 0) + v) & 31;
        if (!delay)
          delay = 32;
        counter = delay;
      }
      break;
    case 7:
    case 8:
      c.slide = 0;
      c.gliss = true;
      c.step = cmd == 7 ? -v : v;
      break;
    default:
      c.envelope = true;
      write(13, (cmd - 1) & 15);
      regs[11] = v;
    }
  }
  void instrument(Channel &c, size_t &p) {
    int b = byte(p++);
    if (b < 128) {
      effect(c, b, byte(p++));
      return;
    }
    int n = (b >> 1) & 31;
    if (n)
      sample(c, n);
    if (b & 64) {
      int v = byte(p++), orn = (v >> 4) | ((b & 1) << 4);
      if (orn) {
        c.ornament = word(word(4) + 2 * orn);
        c.ornPos = c.ornament + 2;
        c.ornTicks = 32;
        c.ornamentOn = true;
      }
      if (v & 15)
        effect(c, v & 15, byte(p++));
    }
  }
  void replay(Channel &c) {
    size_t p = c.previous;
    int b = byte(p++);
    if (b < 128)
      instrument(c, p);
    else
      sample(c, b & 31);
  }
  void interpret(Channel &c) {
    if (c.skip) {
      --c.skip;
      if (c.repeat)
        replay(c);
      return;
    }
    c.repeat = false;
    size_t p = c.address;
    int b = byte(c.address++);
    if (b < 0x60) {
      c.note = b;
      c.previous = p;
      instrument(c, c.address);
    } else if (b < 0x6f)
      effect(c, b - 0x60, byte(c.address++));
    else if (b < 0x80) {
      c.mix = c.enabled = false;
      if (b != 0x6f)
        effect(c, b - 0x6f, byte(c.address++));
    } else if (b < 0xa0) {
      c.note = uint8_t(c.note + ((b & 16) ? -(b & 15) : b & 15));
      replay(c);
    } else if (b < 0xc0) {
      c.skip = b & 15;
      if (b & 16) {
        c.repeat = c.skip != 0;
        replay(c);
      }
    } else {
      c.previous = p;
      sample(c, b & 31);
    }
  }
  void row() {
    for (int i = 2; i >= 0; --i)
      interpret(channels[i]);
  }
  void change(Channel &c, int &mixer) {
    mixer <<= 1;
    if (!c.enabled) {
      c.amp = 0;
      return;
    }
    int b = byte(c.smpPos), flags = byte(c.smpPos + 1);
    c.amp = b & 15;
    if (c.amp) {
      c.amp = uint8_t(c.amp - c.volume);
      if (s8(c.amp) < 0)
        c.amp = 0;
    } else if (c.envelope)
      c.amp = 16;
    if (flags & 32) {
      mixer |= 8;
      regs[6] = ((b & 240) >> 3) + (flags >> 7);
    }
    if (flags & 64)
      mixer |= 1;
    int n = c.note;
    if (c.ornamentOn) {
      n += byte(c.ornPos);
      c.ornTicks = s8(c.ornTicks - 1);
      if (!c.ornTicks) {
        // Ornament loop 32 borrows the sample loop bounds.
        int p = byte(c.ornament) == 32 ? c.sample : c.ornament;
        c.ornTicks = s8(byte(p + 1));
        c.ornPos = c.ornament + 2 + byte(p);
      } else
        ++c.ornPos;
    }
    n = std::min(int(uint8_t(n + c.transpose)), 95);
    int off = ((flags & 15) << 8) + byte(c.smpPos + 2);
    c.tone = notes[n] + ((flags & 16) ? off : -off);
    c.smpTicks = s8(c.smpTicks - 1);
    if (!c.smpTicks) {
      c.smpTicks = s8(byte(c.sample + 1));
      int loop = byte(c.sample);
      if (loop == 32)
        c.enabled = c.ornamentOn = false;
      c.smpPos = c.sample + 2 + loop * 3;
    } else
      c.smpPos += 3;
    if (c.gliss) {
      c.tone += c.slide;
      c.slide = s16(c.slide + c.step);
    }
    c.tone &= 4095;
  }
  bool frame() override {
    writes.clear();
    if (tick >= song.interrupts)
      return false;
    counter = uint8_t(counter - 1);
    if (!counter) {
      counter = delay;
      lines = uint8_t(lines - 1);
      if (!lines)
        patterns(true);
      row();
    }
    int mixer = 0;
    for (int i = 2; i >= 0; --i)
      change(channels[i], mixer);
    mixer = (~mixer) & 63;
    for (int i = 0; i < 3; ++i)
      if (!channels[i].mix)
        mixer |= 9 << i;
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
std::unique_ptr<Tracker> openSqt(std::vector<uint8_t> d) {
  return std::make_unique<Sqt>(std::move(d));
}
} // namespace ay
