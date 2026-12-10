// FXM routines ported from Sergey Bulba's AY_Emul 3.0 beta Players.pas.
#include "tracker.h"
#include <algorithm>
#include <set>
namespace ay {
namespace {
constexpr int notes[] = {
    0xfbf, 0xedc, 0xe07, 0xd3d, 0xc7f, 0xbcc, 0xb22, 0xa82, 0x9eb, 0x95d, 0x8d6,
    0x857, 0x7df, 0x76e, 0x703, 0x69f, 0x640, 0x5e6, 0x591, 0x541, 0x4f6, 0x4ae,
    0x46b, 0x42c, 0x3f0, 0x3b7, 0x382, 0x34f, 0x320, 0x2f3, 0x2c8, 0x2a1, 0x27b,
    0x257, 0x236, 0x216, 0x1f8, 0x1dc, 0x1c1, 0x1a8, 0x190, 0x179, 0x164, 0x150,
    0x13d, 0x12c, 0x11b, 0x10b, 0xfc,  0xee,  0xe0,  0xd4,  0xc8,  0xbd,  0xb2,
    0xa8,  0x9f,  0x96,  0x8d,  0x85,  0x7e,  0x77,  0x70,  0x6a,  0x64,  0x5e,
    0x59,  0x54,  0x4f,  0x4b,  0x47,  0x43,  0x3f,  0x3b,  0x38,  0x35,  0x32,
    0x2f,  0x2d,  0x2a,  0x28,  0x25,  0x23,  0x21};
struct Fxm : Tracker {
  struct Channel {
    uint16_t address = 0, sample = 0, ornament = 0, smpPos = 0, ornPos = 0,
             tone = 0;
    uint8_t mixer = 8, note = 0, volume = 0, amp = 0, transpose = 0, count = 1,
            ticks = 0;
    bool sustain = false, continuing = false, relativeNote = false;
    std::vector<uint16_t> stack;
  };
  std::vector<uint8_t> data;
  std::array<Channel, 3> channels{};
  int base = 0, noise = 0;
  uint64_t length = 0;
  int byte(int p) const {
    if (unsigned(p) >= data.size())
      throw std::runtime_error("FXM read outside module");
    return data[p];
  }
  int word(int p) const { return byte(p) | (byte(p + 1) << 8); }
  std::unique_ptr<Tracker> clone() const override {
    return std::make_unique<Fxm>(*this);
  }
  explicit Fxm(std::vector<uint8_t> d) : data(std::move(d)) {
    song.format = "FXM";
    song.version = 1;
    if (data.size() < 12 || data.size() > 65542)
      throw std::runtime_error("Invalid FXM size");
    if (std::string(data.begin(), data.begin() + 4) != "FXSM")
      throw std::runtime_error("Invalid FXM header");
    base = word(4);
    if (data.size() - 6 > size_t(65536 - base))
      throw std::runtime_error("Invalid FXM load address");
    for (int i = 0; i < 3; ++i)
      channels[i].address = word(6 + 2 * i);
    length = scan();
  }
  int mem(int p) const { return byte(p >= base ? p - base + 6 : -1); }
  // Until selected, instruments start at address zero in AY_Emul RAM.
  int instrument(int p, int start) const {
    return !start && p < base ? 0 : mem(p);
  }
  int pointer(int p) const { return mem(p) | (mem(p + 1) << 8); }
  static void push(std::vector<uint16_t> &stack, int value) {
    if (stack.size() >= 65536)
      throw std::runtime_error("FXM stack overflow");
    stack.push_back(value);
  }
  static int pop(std::vector<uint16_t> &stack) {
    if (stack.empty())
      throw std::runtime_error("FXM stack underflow");
    int v = stack.back();
    stack.pop_back();
    return v;
  }
  static bool repeat(std::vector<uint16_t> &stack) {
    if (stack.size() < 2)
      throw std::runtime_error("Invalid FXM repeat");
    if (uint8_t(--stack[stack.size() - 2]))
      return true;
    stack.resize(stack.size() - 2);
    return false;
  }
  uint64_t scan() const {
    using Addresses = std::array<int, 3>;
    Addresses p{}, target{};
    std::array<std::vector<uint16_t>, 3> stacks;
    std::array<uint8_t, 3> count{1, 1, 1}, flags{};
    for (int i = 0; i < 3; ++i)
      p[i] = channels[i].address;
    // FXM_Loop_Found replays this same prefix for every proposed loop target.
    std::set<Addresses> visited;
    bool prefix = true;
    for (int tick = 0; tick < 180000; ++tick) {
      if (prefix)
        visited.insert(p);
      for (int i = 0; i < 3; ++i) {
        if (--count[i])
          continue;
        auto &pc = p[i];
        auto &stack = stacks[i];
        flags[i] = 0;
        for (int n = 0;; ++n) {
          if (n == 65536)
            throw std::runtime_error("Nonterminating FXM pattern");
          int b = mem(pc);
          if (b < 0x80 || b >= 0x8f) {
            count[i] = mem(pc + 1);
            pc += 2;
            break;
          }
          if (b == 0x80) {
            pc = pointer(pc + 1);
            target[i] = pc;
            flags[i] |= 1;
          } else if (b == 0x81) {
            push(stack, pc + 3);
            pc = pointer(pc + 1);
          } else if (b == 0x82) {
            if (prefix)
              visited.insert(p);
            push(stack, mem(pc + 1));
            pc += 2;
            push(stack, pc);
          } else if (b == 0x83) {
            if (repeat(stack)) {
              pc = stack.back();
              target[i] = pc - 2;
              flags[i] |= 2;
            } else
              ++pc;
          } else if (b == 0x89)
            pc = pop(stack);
          else if (b == 0x86 || b == 0x87 || b == 0x8c)
            pc += 3;
          else if (b == 0x8a || b == 0x8b)
            ++pc;
          else
            pc += 2;
        }
      }
      if (flags[0] && flags[1] && flags[2] &&
          ((flags[0] | flags[1] | flags[2]) & 1)) {
        prefix = false;
        if (visited.contains(target))
          return tick;
      }
    }
    return 15000;
  }
  uint64_t duration(uint64_t budget) const override {
    if (length >= budget)
      throw std::runtime_error("FXM duration exceeds scan budget");
    return length;
  }
  void change(Channel &c) {
    if (!--c.ticks) {
      for (int n = 0;; ++n) {
        if (n == 65536)
          throw std::runtime_error("Nonterminating FXM sample");
        int b = instrument(c.smpPos++, c.sample);
        if (b == 0x80) {
          c.smpPos = pointer(c.smpPos);
          continue;
        }
        if (b < 0x1e) {
          c.volume = b;
          c.ticks = instrument(c.smpPos++, c.sample);
        } else {
          c.volume = b - 0x32;
          c.ticks = 1;
        }
        break;
      }
    }
    if (c.tone) {
      for (int n = 0;; ++n) {
        if (n == 65536)
          throw std::runtime_error("Nonterminating FXM ornament");
        int b = instrument(c.ornPos++, c.ornament);
        if (b == 0x80)
          c.ornPos = pointer(c.ornPos);
        else if (b == 0x82 || b == 0x83)
          c.relativeNote = b == 0x82;
        else if (b == 0x84)
          c.mixer ^= 9;
        else {
          if (c.relativeNote) {
            c.note += b;
            c.tone = notes[std::min(int(c.note), 83)];
          } else
            c.tone += int8_t(b);
          break;
        }
      }
    }
  }
  void interpret(Channel &c) {
    for (int n = 0;; ++n) {
      if (n == 65536)
        throw std::runtime_error("Nonterminating FXM row");
      int b = mem(c.address++);
      if (b < 0x80) {
        if (b) {
          c.note = b - 1 + c.transpose;
          c.tone = notes[std::min(int(c.note), 83)];
          c.relativeNote = false;
        } else
          c.tone = 0;
        c.count = mem(c.address++);
        c.ornPos = c.ornament;
        if (c.continuing)
          change(c);
        else {
          c.continuing = c.sustain;
          c.smpPos = c.sample;
          c.volume = instrument(c.smpPos++, c.sample);
          c.ticks = instrument(c.smpPos++, c.sample);
        }
        break;
      }
      switch (b) {
      case 0x80:
        c.address = pointer(c.address);
        break;
      case 0x81:
        push(c.stack, c.address + 2);
        c.address = pointer(c.address);
        break;
      case 0x82:
        push(c.stack, mem(c.address++));
        push(c.stack, c.address);
        break;
      case 0x83:
        if (repeat(c.stack))
          c.address = c.stack.back();
        break;
      case 0x84:
        noise = mem(c.address++);
        break;
      case 0x85:
        c.mixer = mem(c.address++);
        break;
      case 0x86:
        c.ornament = pointer(c.address);
        c.address += 2;
        break;
      case 0x87:
        c.sample = pointer(c.address);
        c.address += 2;
        break;
      case 0x88:
        c.transpose = mem(c.address++);
        break;
      case 0x89:
        c.address = pop(c.stack);
        break;
      case 0x8a:
      case 0x8b:
        c.sustain = b == 0x8a;
        c.continuing = false;
        break;
      case 0x8c:
        c.address += 2;
        break;
      case 0x8d:
        noise = (noise + mem(c.address++)) & 31;
        break;
      case 0x8e:
        c.transpose += mem(c.address++);
        break;
      case 0x8f:
        push(c.stack, c.transpose);
        break;
      case 0x90:
        c.transpose = pop(c.stack);
        break;
      }
    }
  }
  bool frame() override {
    writes.clear();
    if (song.interrupts >= length)
      return false;
    for (auto &c : channels) {
      if (--c.count)
        change(c);
      else
        interpret(c);
      c.amp = c.tone ? (c.volume & 15) : 0;
    }
    regs[6] = noise & 31;
    int mixer =
        channels[0].mixer | (channels[1].mixer << 1) | (channels[2].mixer << 2);
    for (int i = 0; i < 3; ++i) {
      write(2 * i, channels[i].tone & 255);
      write(2 * i + 1, (channels[i].tone >> 8) & 15);
    }
    for (int i = 0; i < 3; ++i)
      write(8 + i, channels[i].amp);
    write(7, mixer & 63);
    write(6, regs[6]);
    write(11, regs[11]);
    write(12, regs[12]);
    ++song.interrupts;
    return true;
  }
};
} // namespace
std::unique_ptr<Tracker> openFxm(std::vector<uint8_t> d) {
  return std::make_unique<Fxm>(std::move(d));
}
} // namespace ay
