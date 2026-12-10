// PSC routines ported from Sergey Bulba's AY_Emul 3.0 beta Players.pas.
#include "pt3.h"
#include "tables.h"
#include "tracker.h"
#include <algorithm>
namespace ay {
namespace {
struct Psc : Tracker {
  struct Channel {
    size_t address = 0;
    uint16_t sample = 0, ornament = 0;
    uint8_t smpPos = 0, smpLoop = 0, ornPos = 0, ornLoop = 0, noise = 0;
    int tone = 0, amp = 0, note = 0, volume = 0, initialVolume = 0, count = 1,
        volumeCounter = 0, volumePeriod = 0, slide = 0, step = 0, accum = 0;
    bool enabled = false, ornamentOn = false, envelope = false, gliss = false,
         sliding = false, releaseSample = false, releaseOrnament = false,
         volumeUp = false;
  };
  std::vector<uint8_t> data;
  std::array<Channel, 3> channels;
  uint64_t tick = 0;
  int position = 0, delay = 0, counter = 1, lines = 1, noiseBase = 0;
  int byte(size_t p) const {
    if (p >= data.size())
      throw std::runtime_error("Invalid PSC offset");
    return data[p];
  }
  int word(size_t p) const { return byte(p) | (byte(p + 1) << 8); }
  std::unique_ptr<Tracker> clone() const override {
    return std::make_unique<Psc>(*this);
  }
  uint64_t duration(uint64_t budget) const override {
    if (song.interrupts - tick >= budget)
      throw std::runtime_error("Tracker duration exceeds scan budget");
    return song.interrupts - tick;
  }
  explicit Psc(std::vector<uint8_t> d) : data(std::move(d)) {
    song.format = "PSC";
    if (data.size() < 78 || data.size() > 65536)
      throw std::runtime_error("Invalid PSC size");
    song.version = byte(8) >= '0' && byte(8) <= '9' ? byte(8) - '0' : 7;
    song.title = text(data, 25, 20);
    song.author = text(data, 49, 20);
    position = word(71);
    delay = byte(73);
    for (auto &c : channels) {
      // Initialization uses relative pointers even in the older player.
      c.sample = word(76) + 76;
      c.ornament = word(word(74)) + word(74);
    }
    int tempo = delay, p = position;
    for (; byte(p + 1) != 255; p += 8) {
      std::array<size_t, 3> addr{};
      std::array<int, 3> counts{1, 1, 1};
      for (int i = 0; i < 3; ++i)
        addr[i] = word(p + 2 + i * 2);
      for (int line = 0; line < byte(p + 1); ++line) {
        for (int i = 0; i < 3; ++i) {
          if (--counts[i])
            continue;
          auto &a = addr[i];
          for (;;) {
            int b = byte(a++);
            if (b >= 0xc0) {
              counts[i] = b - 0xbf;
              break;
            }
            if (b == 0x6e)
              tempo = byte(a++);
            else if (b >= 0x67 && b <= 0x7b)
              a += (b == 0x7a && i == 1) ? 3 : 1;
          }
        }
        song.interrupts += tempo;
      }
    }
    int loop = word(p + 2);
    if (loop < position || loop >= p || (loop - position) % 8)
      throw std::runtime_error("Invalid PSC loop");
  }
  void interpret(Channel &c) {
    bool noOrnament = false, mute = false, volumeSlide = false,
         portamento = false, slide = false, volume = false, note = false;
    int period = 0;
    auto next = [&] { return byte(c.address++); };
    for (;;) {
      int b = next();
      if (b >= 0xc0) {
        c.count = b - 0xbf;
        break;
      } else if (b >= 0xa0)
        c.ornament =
            word(word(74) + 2 * (b - 0xa0)) + (song.version > 3 ? word(74) : 0);
      else if (b >= 0x80)
        c.sample = word(76 + 2 * (b - 0x80)) + (song.version > 3 ? 76 : 0);
      else if (b >= 0x7e)
        continue;
      else if (b == 0x7d)
        c.releaseSample = true;
      else if (b == 0x7c) {
        noOrnament = volumeSlide = portamento = slide = volume = note = false;
        mute = true;
      } else if (b == 0x7b) {
        int v = next();
        if (&c == &channels[1])
          noiseBase = v;
      } else if (b == 0x7a) {
        int shape = next();
        if (&c == &channels[1]) {
          write(13, shape & 15);
          regs[11] = next();
          regs[12] = next();
        }
      } else if (b == 0x71) {
        c.releaseOrnament = true;
        next();
      } else if (b == 0x70) {
        volumeSlide = true;
        period = next();
      } else if (b == 0x6f) {
        noOrnament = true;
        next();
      } else if (b == 0x6e)
        delay = next();
      else if (b == 0x6d) {
        portamento = true;
        c.step = next();
      } else if (b == 0x6c || b == 0x6b) {
        slide = true;
        int v = next();
        c.step = b == 0x6b ? v : -s8(v);
      } else if (b >= 0x67)
        next();
      else if (b >= 0x57) {
        c.envelope = b == 0x57;
        c.initialVolume = c.envelope ? 15 : b - 0x57;
        volume = true;
      } else {
        c.note = b;
        note = volume = true;
      }
    }
    if (note) {
      c.releaseOrnament = c.releaseSample = c.sliding = false;
      c.ornamentOn = c.enabled = true;
      c.accum = c.slide = c.noise = c.volumeCounter = c.smpPos = c.ornPos = 0;
    }
    if (volume)
      c.volume = c.initialVolume;
    if (slide) {
      c.gliss = false;
      c.sliding = true;
    }
    if (portamento) {
      if (c.note >= int(std::size(ascNotes)))
        throw std::runtime_error("Invalid PSC slide note");
      c.slide = s16(c.tone - ascNotes[c.note]);
      c.gliss = c.sliding = true;
      if (c.slide >= 0)
        c.step = -c.step;
    }
    if (volumeSlide) {
      c.volumeUp = !(period & 64);
      c.volumePeriod = c.volumeUp ? period : uint8_t(-s8(period | 128));
      c.volumeCounter = c.volumePeriod;
    }
    if (mute)
      c.releaseOrnament = c.ornamentOn = c.enabled = c.releaseSample =
          c.sliding = false;
    if (noOrnament)
      c.ornamentOn = false;
  }
  void advance(int flags, uint8_t &pos, uint8_t &loop, bool &release,
               bool &enabled) {
    if (!(flags & 128))
      loop = pos;
    if (!(flags & 64) && !release) {
      pos = loop;
      return;
    }
    if (!(flags & 64))
      release = false;
    if (!(flags & 32))
      enabled = false;
    ++pos;
  }
  void change(Channel &c, int &mixer) {
    if (!c.enabled) {
      c.amp = 0;
      return;
    }
    if (c.ornamentOn) {
      size_t p = c.ornament + c.ornPos * 2;
      int b = byte(p);
      c.noise += b;
      uint8_t n = c.note + byte(p + 1);
      if (s8(n) < 0)
        n += 0x56;
      if (n > 0x55)
        n -= 0x56;
      c.note = std::min(int(n), 0x55);
      advance(b, c.ornPos, c.ornLoop, c.releaseOrnament, c.ornamentOn);
    }
    if (c.note >= int(std::size(ascNotes)))
      throw std::runtime_error("Invalid PSC note");
    size_t p = c.sample + c.smpPos * 6;
    c.accum = s16(c.accum + word(p));
    c.tone = ascNotes[c.note] + c.accum;
    if (c.sliding) {
      c.slide = s16(c.slide + c.step);
      if (c.gliss &&
          ((c.slide < 0 && c.step <= 0) || (c.slide >= 0 && c.step >= 0)))
        c.sliding = false;
      c.tone += c.slide;
    }
    c.tone &= 4095;
    int b = byte(p + 4), delta = int(bool(b & 2)) - int(bool(b & 4));
    mixer |= (b & 9) << 3;
    if (c.volumeCounter && !--c.volumeCounter) {
      delta += c.volumeUp ? 1 : -1;
      c.volumeCounter = c.volumePeriod;
    }
    c.volume = std::clamp(c.volume + delta, 0, 15);
    c.amp = ((c.volume + 1) * (byte(p + 3) & 15)) >> 4;
    if (c.envelope && !(b & 16))
      c.amp |= 16;
    if ((c.amp & 16) && (b & 8)) {
      uint16_t env = (regs[11] | (regs[12] << 8)) + s8(byte(p + 2));
      regs[11] = uint8_t(env);
      regs[12] = env >> 8;
    } else {
      c.noise += byte(p + 2);
      if (!(b & 8))
        regs[6] = c.noise & 31;
    }
    advance(b, c.smpPos, c.smpLoop, c.releaseSample, c.enabled);
  }
  bool frame() override {
    writes.clear();
    if (tick >= song.interrupts)
      return false;
    if (!--counter) {
      if (!--lines) {
        if (byte(position + 1) == 255)
          position = word(position + 2);
        lines = byte(position + 1);
        if (!lines)
          lines = 65536;
        for (int i = 0; i < 3; ++i) {
          channels[i].address = word(position + 2 + i * 2);
          channels[i].count = 1;
        }
        position = uint16_t(position + 8);
      }
      for (auto &c : channels)
        if (!--c.count)
          interpret(c);
      for (auto &c : channels)
        c.noise += noiseBase;
      counter = delay ? delay : 65536;
    }
    int mixer = 0;
    for (auto &c : channels) {
      change(c, mixer);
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
std::unique_ptr<Tracker> openPsc(std::vector<uint8_t> d) {
  return std::make_unique<Psc>(std::move(d));
}
} // namespace ay
