// PSM routines ported from Sergey Bulba's AY_Emul 3.0 beta Players.pas.
#include "tracker.h"
#include <algorithm>
namespace ay {
namespace {
constexpr int notes[] = {
    0xd3d, 0xc7f, 0xbcb, 0xb22, 0xa82, 0x9eb, 0x95d, 0x8d6, 0x857, 0x7df, 0x76e,
    0x703, 0x69f, 0x63f, 0x5e6, 0x591, 0x541, 0x4f6, 0x4ae, 0x46b, 0x42c, 0x3f0,
    0x3b7, 0x382, 0x34f, 0x320, 0x2f3, 0x2c8, 0x2a1, 0x27b, 0x257, 0x236, 0x216,
    0x1f8, 0x1dc, 0x1c1, 0x1a8, 0x190, 0x179, 0x164, 0x150, 0x13d, 0x12c, 0x11b,
    0x10b, 0x0fc, 0x0ee, 0x0e0, 0x0d4, 0x0c8, 0x0bd, 0x0b2, 0x0a8, 0x09f, 0x096,
    0x08d, 0x085, 0x07e, 0x077, 0x070, 0x06a, 0x064, 0x05e, 0x059, 0x054, 0x04f,
    0x04b, 0x047, 0x043, 0x03f, 0x03b, 0x038, 0x035, 0x032, 0x02f, 0x02d, 0x02a,
    0x028, 0x025, 0x023, 0x021, 0x01f, 0x01e, 0x01c, 0x01a, 0x019, 0x018, 0x016,
    0x015, 0x014, 0x013, 0x012, 0x011, 0x010, 0x00f, 0x00e};
struct Psm : Tracker {
  struct Channel {
    uint16_t address = 0, ret = 0, shift = 0, tone = 0;
    uint8_t skip = 0, count = 1, amp = 0, returns = 0, vol = 0, level = 0,
            loops = 0, orn = 0, shape = 0, div = 0, sample = 0;
    uint8_t ornTick = 0, smpTick = 0;
    int8_t note = -128;
  };
  std::vector<uint8_t> data;
  std::array<Channel, 3> channels{};
  uint64_t length = 0;
  int positions = 0, samples = 0, ornaments = 0, patterns = 0, position = 0,
      delay = 0, counter = 1, transpose = 0;
  bool finished = false;
  int byte(int p) const {
    if (unsigned(p) >= data.size())
      throw std::runtime_error("PSM read outside module");
    return data[p];
  }
  int word(int p) const { return byte(p) | (byte(p + 1) << 8); }
  std::unique_ptr<Tracker> clone() const override {
    return std::make_unique<Psm>(*this);
  }
  explicit Psm(std::vector<uint8_t> d) : data(std::move(d)) {
    song.format = "PSM";
    song.version = 1;
    if (data.size() < 12 || data.size() > 65536)
      throw std::runtime_error("Invalid PSM size");
    positions = word(0);
    samples = word(2);
    ornaments = word(4);
    patterns = word(6);
    if (positions < 8 || byte(positions) == 255)
      throw std::runtime_error("Invalid PSM positions");
    int start = 8;
    if (positions >= 13 &&
        std::equal(data.begin() + 8, data.begin() + 13, "psm1"))
      start = 13;
    if (positions > start)
      song.title = text(data, start, positions - start);
    length = scan();
    pattern();
  }
  uint64_t scan() const {
    uint64_t total = 0;
    for (int p = positions;; p += 2) {
      int id = byte(p);
      if (id == 255) {
        int loop = byte(p + 1);
        if (loop != 255 && positions + loop > p - 2)
          throw std::runtime_error("Invalid PSM loop");
        break;
      }
      if ((p - positions) / 2 >= 256)
        throw std::runtime_error("Invalid PSM position count");
      int head = patterns + id * 7, pc = word(head + 5), tempo = byte(head),
          skip = 1, ret = 0, returns = 0;
      // GetTimePSM counts command bytes and reads the address at the opcode.
      for (int n = 0;; ++n) {
        if (n == 65536)
          throw std::runtime_error("Nonterminating PSM pattern");
        if (returns && !--returns)
          pc = ret;
        int b = byte(pc);
        if (b == 255)
          break;
        if (b <= 0x60 || b == 0x90 || (b >= 0xfc && b <= 0xfe))
          total += tempo * skip;
        else if (b >= 0xb1 && b <= 0xb7)
          ++pc;
        else if (b >= 0xb8 && b <= 0xf8)
          skip = b - 0xb7;
        else if (b == 0xf9) {
          ret = pc + 3;
          returns = byte(pc + 2);
          pc = word(pc) - 1;
        }
        ++pc;
      }
    }
    return total;
  }
  uint64_t duration(uint64_t budget) const override {
    if (length >= budget)
      throw std::runtime_error("PSM duration exceeds scan budget");
    return length;
  }
  void pattern() {
    int id = byte(positions + position * 2), head = patterns + id * 7;
    transpose = byte(positions + position * 2 + 1) + 48;
    delay = byte(head);
    for (int i = 0; i < 3; ++i) {
      auto &c = channels[i];
      c.address = word(head + 1 + 2 * i);
      c.note = uint8_t(c.note) | 128;
      c.count = 1;
      c.returns = 0;
    }
  }
  void envelope(int shape, int period) {
    write(13, shape);
    regs[11] = uint8_t(period);
    regs[12] = period >> 8;
  }
  void fixedEnvelope(Channel &c) {
    envelope(c.shape - 0xb1 + 8, c.div >= 0xf1 ? (c.div & 15) << 8 : c.div);
  }
  void interpret(Channel &c) {
    if (c.returns && !--c.returns)
      c.address = c.ret;
    for (int n = 0;; ++n) {
      if (n == 65536)
        throw std::runtime_error("Nonterminating PSM row");
      int b = byte(c.address++);
      if (b < 0x60) {
        c.note = (c.note < 0 ? transpose : c.note) - b;
        if (c.note < 0)
          c.note += 96;
        c.level = c.vol;
        c.smpTick = 0;
        c.shift = 0;
        c.loops = 1;
        c.ornTick &= int8_t(c.ornTick) < 0 ? 0xe0 : 0xc0;
        if ((c.ornTick & 64) && c.orn >= 33) {
          if (c.shape >= 0xb1)
            fixedEnvelope(c);
          else {
            int offset = c.shape - 0xa1;
            int note = uint8_t((offset & 12) * 3 + c.note);
            if (note >= 48)
              note -= 48;
            if (note >= 48)
              note -= 48;
            if (note >= 48)
              throw std::runtime_error("Invalid PSM envelope note");
            envelope(((offset & 3) << 1) | 8, notes[note + 48]);
          }
        }
        break;
      }
      if (b == 0x60) {
        c.smpTick |= 128;
        break;
      }
      if (b < 0x70)
        c.sample = b - 0x61;
      else if (b < 0x90) {
        c.orn = b - 0x70;
        c.ornTick = 0;
      } else if (b == 0x90)
        break;
      else if (b < 0xa0)
        c.vol = b - 0x90;
      else if (b == 0xa0)
        c.ornTick = b;
      else if (b <= 0xb0) {
        c.orn = 33;
        c.shape = b;
        c.ornTick |= 64;
      } else if (b <= 0xb7) {
        c.shape = b;
        c.div = byte(c.address++);
        fixedEnvelope(c);
        c.ornTick |= 64;
      } else if (b <= 0xf8)
        c.skip = b - 0xb7;
      else if (b == 0xf9) {
        c.ret = c.address + 3;
        c.returns = byte(uint16_t(c.address + 2));
        c.address = word(c.address);
      } else if (b <= 0xfb)
        c.orn = b - 0xfa + 32;
      else
        break;
    }
    c.count = c.skip;
  }
  void change(Channel &c, int &mixer) {
    int orn = word(ornaments + 2 * c.orn), smp = word(samples + 2 * c.sample);
    // Envelope selectors can point past the module into zero-filled RAM.
    auto ornByte = [&](int p) {
      return c.orn >= 32 && p < 65536 && size_t(p) >= data.size() ? 0 : byte(p);
    };
    uint8_t n = c.note & 127;
    if (!(c.ornTick & 0x60))
      n += ornByte(orn + 2 + c.ornTick);
    int p = smp + 2 + uint8_t(3 * c.smpTick);
    int b = byte(p), b1 = byte(p + 1);
    int delta = ((b1 & 7) << 8) + byte(p + 2);
    if (b1 & 4)
      delta -= 2048;
    c.shift += delta;
    int tone = int16_t(notes[std::clamp(int(int8_t(n)), 0, 95)] + c.shift);
    c.tone = std::clamp(tone, 0, 4095);
    c.amp = ((b & 15) | ((c.ornTick & 64) ? 16 : 0)) + c.level - 15;
    if (int8_t(c.amp) < 0 || (c.smpTick & 128))
      c.amp = 0;
    mixer |= (b >> 1) & 0x48;
    if (c.smpTick & 128)
      mixer |= 64;
    if (!(b & 128) && c.amp)
      regs[6] = b1 >> 3;
    int tick = (c.smpTick & 31) + 1, last = byte(smp), loop = byte(smp + 1);
    if (tick > (last & 31)) {
      if (!(loop & 0xe0))
        c.smpTick |= 128;
      else {
        tick = loop & 31;
        if (!--c.loops) {
          c.loops = loop >> 5;
          c.level = std::clamp(
              c.level + ((last & 32) ? -(last >> 6) - 1 : last >> 6), 0, 15);
        }
      }
    }
    c.smpTick = (c.smpTick & 0xe0) | (tick & 31);
    tick = (c.ornTick & 31) + 1;
    if (tick > ornByte(orn)) {
      loop = ornByte(orn + 1);
      if (loop & 128)
        tick = loop;
      else
        c.ornTick |= 32;
    }
    c.ornTick = (c.ornTick & 0xe0) | (tick & 31);
    mixer >>= 1;
  }
  bool frame() override {
    writes.clear();
    if (song.interrupts >= length)
      return false;
    for (int i = 0; i < 3; ++i)
      write(8 + i, 0);
    if (!finished && !--counter) {
      for (int i = 2; i >= 0; --i) {
        auto &c = channels[i];
        if (--c.count)
          continue;
        if (i == 2 && byte(c.address) == 255) {
          if (byte(positions + 2 * (++position)) == 255) {
            position = byte(positions + 2 * position + 1);
            if (position == 255) {
              finished = true;
              break;
            }
          }
          pattern();
        }
        interpret(c);
      }
      counter = delay ? delay : 256;
    }
    if (finished) {
      ++song.interrupts;
      return true;
    }
    int mixer = 0;
    for (auto &c : channels)
      change(c, mixer);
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
std::unique_ptr<Tracker> openPsm(std::vector<uint8_t> d) {
  return std::make_unique<Psm>(std::move(d));
}
} // namespace ay
