// FTC routines ported from Sergey Bulba's AY_Emul 3.0 beta Players.pas.
#include "tables.h"
#include "tracker.h"
#include <algorithm>
#include <cmath>
namespace ay {
namespace {
constexpr int ftNotes[] = {
    0x0d10, 0x0c58, 0x0ba0, 0x0b00, 0x0a60, 0x09c8, 0x0940, 0x08b8, 0x0840,
    0x07c0, 0x0750, 0x06f0, 0x0688, 0x062c, 0x05d0, 0x0580, 0x0530, 0x04e4,
    0x04a0, 0x045c, 0x0420, 0x03e0, 0x03a8, 0x0378, 0x0344, 0x0316, 0x02e8,
    0x02c0, 0x0298, 0x0272, 0x0250, 0x022e, 0x0210, 0x01f0, 0x01d4, 0x01bc,
    0x01a2, 0x018b, 0x0174, 0x0160, 0x014c, 0x0139, 0x0128, 0x0117, 0x0108,
    0x00f8, 0x00ea, 0x00de, 0x00d1, 0x00c5, 0x00ba, 0x00b0, 0x00a6, 0x009c,
    0x0094, 0x008b, 0x0084, 0x007c, 0x0075, 0x006f, 0x0068, 0x0062, 0x005d,
    0x0058, 0x0053, 0x004e, 0x004a, 0x0045, 0x0042, 0x003e, 0x003a, 0x0037,
    0x0034, 0x0031, 0x002e, 0x002c, 0x0029, 0x0027, 0x0025, 0x0022, 0x0021,
    0x001f, 0x001d, 0x001b, 0x001a, 0x0018, 0x0017, 0x0016, 0x0014, 0x0013,
    0x0012, 0x0011, 0x0010, 0x000f, 0x000e, 0x000d};
struct Ftc : Tracker {
  struct Channel {
    uint16_t address = 0, sample = 0x52, ornament = 0, tone = 0, env = 0,
             envAcc = 0;
    uint8_t smpPos = 0, smpLoop = 0, smpLength = 0, ornPos = 0, ornLoop = 0,
            ornLength = 1, noise = 0, noiseAcc = 0, smpNoise = 0, noteAcc = 0,
            note = 0, prev = 0, amp = 0, volume = 15;
    int8_t count = 0, volSlide = 0;
    int16_t toneAcc = 0, addition = 0, slide = 0, step = 0;
    int direction = 0, speed = 0;
    bool enabled = false, envelope = false;
  };
  std::vector<uint8_t> data;
  std::array<Channel, 3> channels{};
  uint64_t length = 0;
  int position = 0, delay = 0, counter = 1, transpose = 0, shape = 0,
      retrig = 0;
  int byte(int p) const {
    if (unsigned(p) >= data.size())
      throw std::runtime_error("FTC read outside module");
    return data[p];
  }
  int word(int p) const { return byte(p) | (byte(p + 1) << 8); }
  std::unique_ptr<Tracker> clone() const override {
    return std::make_unique<Ftc>(*this);
  }
  explicit Ftc(std::vector<uint8_t> d) : data(std::move(d)) {
    song.format = "FTC";
    if (data.size() < 215 || data.size() > 65536)
      throw std::runtime_error("Invalid FTC size");
    if (byte(67) == '0' && byte(68) >= '0' && byte(68) <= '9')
      song.version = byte(68) - '0';
    song.title = text(data, 8, 42);
    delay = byte(69);
    for (auto &c : channels)
      c.ornament = word(146);
    length = scan();
    patterns();
  }
  int pattern(int pos, int ch) const {
    return word(word(75) + byte(212 + 2 * pos) * 6 + 2 * ch);
  }
  void patterns() {
    transpose = byte(213 + 2 * position);
    for (int i = 0; i < 3; ++i)
      channels[i].address = pattern(position, i);
  }
  uint64_t scan() const {
    int tempo = delay, pos = 0;
    uint64_t ticks = 0;
    for (; byte(212 + 2 * pos) != 255; ++pos) {
      if (pos >= 256)
        throw std::runtime_error("Invalid FTC positions");
      std::array<int, 3> p{}, skip{};
      for (int i = 0; i < 3; ++i)
        p[i] = pattern(pos, i);
      for (int row = 0;; ++row) {
        if (!skip[0] && byte(p[0]) == 255)
          break;
        if (row >= 256)
          throw std::runtime_error("Invalid FTC pattern length");
        for (int i = 0; i < 3; ++i) {
          if (skip[i]) {
            --skip[i];
            continue;
          }
          for (;;) {
            int b = byte(p[i]++);
            if (b == 0x30 || (b >= 0x60 && b <= 0xcb))
              break;
            if (b >= 0x40 && b <= 0x5f) {
              skip[i] = b - 0x40;
              break;
            }
            if ((b >= 0x31 && b <= 0x3e) || b == 0xed)
              p[i] += 2;
            else if (b == 0xee || b == 0xef)
              ++p[i];
            else if (b >= 0xf0)
              tempo = byte(p[i]++);
          }
        }
        ticks += tempo;
      }
    }
    if (!pos || byte(70) >= pos)
      throw std::runtime_error("Invalid FTC positions");
    return ticks;
  }
  uint64_t duration(uint64_t budget) const override {
    if (length >= budget)
      throw std::runtime_error("FTC duration exceeds scan budget");
    return length;
  }
  int frequency(int n) const {
    if (n >= 96)
      throw std::runtime_error("Invalid FTC slide note");
    if (song.version < 7)
      return PT3NoteTable_ST[n];
    return byte(50) == 2 ? ftNotes[n] : stNotes[n];
  }
  void interpret(Channel &c, int ch) {
    int mode = 2;
    auto next = [&]() { return byte(c.address++); };
    for (int i = 0;; ++i) {
      if (i == 65536)
        throw std::runtime_error("Nonterminating FTC row");
      int b = next();
      if (b < 0x20) {
        int p = word(82 + b * 2);
        c.smpLoop = byte(p + 1);
        c.smpLength = byte(p + 2) + 1;
        c.sample = p + 3;
      } else if (b < 0x30)
        c.volume = b - 0x20;
      else if (b == 0x30 || (b >= 0x60 && b <= 0xcb)) {
        c.enabled = b != 0x30;
        if (c.enabled) {
          c.prev = c.note;
          c.note = transpose + b - 0x60;
        }
        c.smpPos = c.ornPos = c.volSlide = 0;
        c.smpNoise = c.noiseAcc = c.noteAcc = 0;
        c.toneAcc = c.envAcc = 0;
        if (mode > 0)
          c.slide = c.direction = 0;
        if (mode > 1)
          c.step = 0;
        c.count = 0;
        break;
      } else if (b < 0x3f) {
        shape = b - 0x30;
        c.envelope = true;
        c.env = word(c.address);
        c.address += 2;
      } else if (b == 0x3f)
        c.envelope = false;
      else if (b < 0x60) {
        c.count = b - 0x40;
        mode = 1;
        break;
      } else if (b <= 0xec) {
        int p = word(146 + 2 * (b - 0xcc));
        c.ornLoop = byte(p + 1);
        c.ornLength = byte(p + 2) + 1;
        c.ornament = p + 3;
        c.ornPos = c.noiseAcc = c.noteAcc = 0;
      } else if (b == 0xed) {
        mode = 1;
        c.step = word(c.address);
        c.address += 2;
      } else if (b == 0xee) {
        mode = 0;
        c.speed = next();
      } else if (b == 0xef) {
        int v = next();
        if (song.version > 7 && v == 254)
          retrig = ch + 1;
        else
          c.noise = v;
      } else
        delay = next();
    }
    if (!mode) {
      c.slide = frequency(c.prev) - frequency(c.note);
      c.direction = c.slide < 0 ? 1 : 2;
      c.step = c.slide < 0 ? c.speed : -c.speed;
    }
  }
  void change(Channel &c, int &mixer) {
    int p = c.ornament + c.ornPos * 2, b = byte(p);
    uint8_t note = c.noteAcc + byte(p + 1), noise = c.noiseAcc + b;
    if (b & 64)
      c.noteAcc = note;
    if (b & 128)
      c.noiseAcc = noise;
    if (++c.ornPos == c.ornLength)
      c.ornPos = c.ornLoop;
    if (c.enabled) {
      p = c.sample + c.smpPos * 5;
      b = byte(p);
      uint8_t j = c.smpNoise + b;
      if (b & 128)
        c.smpNoise = j;
      if (b & 64)
        mixer |= 64;
      else
        regs[6] = (j + c.noise + noise) & 31;
      c.addition = c.toneAcc + word(p + 1);
      b = byte(p + 2);
      if (b & 128)
        c.toneAcc = c.addition;
      if (b & 64)
        mixer |= 8;
      b = byte(p + 3);
      if (b & 32)
        c.volSlide = std::clamp(c.volSlide + ((b & 16) ? -1 : 1), -15, 15);
      int level = std::clamp(c.volSlide + (b & 15), 0, 15);
      c.amp =
          int(std::nearbyint((c.volume * 17 + (c.volume > 7)) * level / 256.0));
      uint16_t env = c.envAcc + int8_t(byte(p + 4));
      if (b & 128)
        c.envAcc = env;
      if ((b & 64) && c.envelope) {
        uint16_t period = c.env - env;
        regs[11] = uint8_t(period);
        regs[12] = period >> 8;
        c.amp |= 16;
      }
      if (++c.smpPos == c.smpLength)
        c.smpPos = c.smpLoop;
    } else {
      c.amp = 0;
      mixer |= 72;
    }
    c.tone = frequency(std::min(int(uint8_t(c.note + note)), 95)) + c.addition;
    c.slide += c.step;
    if ((c.direction == 1 && c.slide >= 0) || (c.direction == 2 && c.slide < 0))
      c.slide = c.step = 0;
    else
      c.tone += c.slide;
    c.tone &= 4095;
    mixer >>= 1;
  }
  bool frame() override {
    writes.clear();
    restart.fill(false);
    if (song.interrupts >= length)
      return false;
    if (!--counter) {
      for (int i = 0; i < 3; ++i) {
        auto &c = channels[i];
        if (--c.count >= 0)
          continue;
        if (!i && byte(c.address) == 255) {
          if (byte(212 + 2 * (++position)) == 255)
            position = byte(70);
          patterns();
        }
        interpret(c, i);
      }
      counter = delay ? delay : 256;
    }
    if (retrig)
      restart[retrig - 1] = true;
    if (regs[13] != shape || retrig)
      write(13, shape);
    retrig = 0;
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
std::unique_ptr<Tracker> openFtc(std::vector<uint8_t> d) {
  return std::make_unique<Ftc>(std::move(d));
}
} // namespace ay
