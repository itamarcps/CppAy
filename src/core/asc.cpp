// ASC routines ported from Sergey Bulba's AY_Emul 3.0 beta Players.pas.
#include "pt3.h"
#include "tables.h"
#include "tracker.h"
#include <algorithm>
namespace ay {
namespace {
struct Asc : Tracker {
  struct Channel {
    size_t address = 0;
    uint16_t sample = 0, smpPos = 0, smpLoop = 0, ornament = 0, ornPos = 0,
             ornLoop = 0, deviation = 0;
    uint8_t noise = 0, noteDelta = 0, ampDelay = 0, ampCounter = 0;
    int note = 0, tone = 0, amp = 0, volume = 0, skip = 0, count = 0,
        noiseBase = 0, slide = 0, step = 0, slideCount = 0, ampDelta = 0;
    bool enabled = false, envelope = false, finished = false, release = false;
  };
  std::vector<uint8_t> data;
  std::array<Channel, 3> channels;
  uint64_t tick = 0;
  int delay = 0, counter = 1, position = 0;
  int byte(size_t p) const {
    if (p >= data.size())
      throw std::runtime_error("Invalid ASC offset");
    return data[p];
  }
  int word(size_t p) const { return byte(p) | (byte(p + 1) << 8); }
  std::unique_ptr<Tracker> clone() const override {
    return std::make_unique<Asc>(*this);
  }
  uint64_t duration(uint64_t budget) const override {
    if (song.interrupts - tick >= budget)
      throw std::runtime_error("Tracker duration exceeds scan budget");
    return song.interrupts - tick;
  }
  Asc(std::vector<uint8_t> d, bool zero) : data(std::move(d)) {
    song.format = zero ? "ASC0" : "ASC";
    song.version = zero ? 0 : 1;
    if (data.size() < (zero ? 9u : 10u) ||
        data.size() > (zero ? 65534u : 65536u))
      throw std::runtime_error("Invalid ASC size");
    if (zero) {
      data.insert(data.begin() + 1, 0);
      for (int p : {2, 4, 6}) {
        int offset = word(p) + 1;
        data[p] = uint8_t(offset);
        data[p + 1] = uint8_t(offset >> 8);
      }
    }
    int positions = byte(8);
    if (!positions || byte(1) >= positions)
      throw std::runtime_error("Invalid ASC positions");
    if (word(2) - positions == 72) {
      song.title = text(data, word(2) - 44, 20);
      song.author = text(data, word(2) - 20, 20);
    }
    delay = byte(0);
    patterns(0);
    auto scan = *this;
    int rows = 0;
    for (int pos = 0; pos < positions; ++pos) {
      scan.patterns(pos);
      while (scan.row(false)) {
        if (++rows > 16384)
          throw std::runtime_error("Invalid ASC duration");
        song.interrupts += scan.delay;
        scan.writes.clear();
      }
    }
  }
  void patterns(int pos) {
    int base = word(2), p = base + 6 * byte(9 + pos);
    for (int i = 0; i < 3; ++i) {
      channels[i].address = uint16_t(base + word(p + 2 * i));
      channels[i].noiseBase = 0;
    }
  }
  void interpret(Channel &c) {
    bool keepSample = false, keepOrnament = false;
    c.slideCount = c.ampCounter = 0;
    auto next = [&] { return byte(c.address++); };
    for (;;) {
      int b = next();
      if (b <= 0x55) {
        c.note = b;
        c.noise = c.noiseBase;
        if (s8(c.slideCount) <= 0)
          c.slide = 0;
        if (!keepSample) {
          c.ampDelta = c.deviation = 0;
          c.smpPos = c.sample;
          c.enabled = true;
          c.finished = c.release = false;
        }
        if (!keepOrnament) {
          c.ornPos = c.ornament;
          c.noteDelta = 0;
        }
        if (c.envelope)
          regs[11] = next();
        break;
      } else if (b < 0x60) {
        if (b == 0x5e)
          c.release = true;
        if (b == 0x5f)
          c.enabled = false;
        break;
      } else if (b < 0xa0)
        c.skip = b - 0x60;
      else if (b < 0xc0)
        c.sample = word(4) + word(word(4) + 2 * (b - 0xa0));
      else if (b < 0xe0)
        c.ornament = word(6) + word(word(6) + 2 * (b - 0xc0));
      else if (b < 0xf0) {
        c.envelope = b == 0xe0;
        c.volume = c.envelope ? 15 : b - 0xe0;
      } else if (b == 0xf0)
        c.noiseBase = next();
      else if (b <= 0xf3) {
        keepSample |= b != 0xf2;
        keepOrnament |= b != 0xf1;
      } else if (b == 0xf4)
        delay = next();
      else if (b == 0xf5 || b == 0xf6) {
        c.step = s8(next()) * (b == 0xf5 ? -16 : 16);
        c.slideCount = 255;
      } else if (b == 0xf7 || b == 0xf9) {
        int ticks = s8(next()), target = byte(c.address);
        if (!ticks)
          throw std::runtime_error("Invalid ASC slide");
        int delta = c.slide / 16;
        if (b == 0xf7)
          keepSample = true;
        if (target < 0x56)
          delta = ascNotes[c.note] - ascNotes[target] + (b == 0xf7 ? delta : 0);
        delta = s16(delta * 16);
        c.step = s16(-delta / ticks);
        c.slide = s16(delta - delta % ticks);
        c.slideCount = uint8_t(ticks);
      } else if (b == 0xfb) {
        int v = next();
        c.ampDelay = uint8_t(v & 32 ? ((v << 3) ^ 248) + 9 : v << 3);
        c.ampCounter = c.ampDelay;
      } else if (b == 0xf8 || b == 0xfa || b == 0xfc || b == 0xfe)
        write(13, b & 15);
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
        if (++position >= byte(8))
          position = byte(1);
        patterns(position);
      }
      interpret(c);
    }
    return true;
  }
  void change(Channel &c, int &mixer) {
    if (!c.enabled || c.finished) {
      c.amp = 0;
      return;
    }
    if (c.ampCounter >= 16) {
      c.ampCounter -= 8;
      if (c.ampDelta < -15)
        ++c.ampDelta;
      else if (c.ampDelta > 15)
        --c.ampDelta;
    } else if (c.ampCounter) {
      c.ampDelta =
          std::clamp(c.ampDelta + ((c.ampCounter & 1) ? -1 : 1), -15, 15);
      c.ampCounter = c.ampDelay;
    }
    int b = byte(c.smpPos), v = byte(c.smpPos + 2), mode = v & 6;
    if (b & 128)
      c.smpLoop = c.smpPos;
    if ((b & 96) == 32)
      c.finished = true;
    c.deviation += s8(byte(c.smpPos + 1));
    mixer |= (v & 9) << 3;
    if (mode == 4 && c.ampDelta > -15)
      --c.ampDelta;
    if (mode == 6 && c.ampDelta < 15)
      ++c.ampDelta;
    c.amp = (std::clamp(c.ampDelta + (v >> 4), 0, 15) * (c.volume + 1)) >> 4;
    int noiseDelta = s8(b << 3) / 8;
    if (mode == 2 && (mixer & 64))
      regs[11] += noiseDelta;
    else
      c.noise += noiseDelta;
    c.smpPos += 3;
    if (b & 64) {
      if (!c.release)
        c.smpPos = c.smpLoop;
      else if (b & 32)
        c.finished = true;
    }
    b = byte(c.ornPos);
    if (b & 128)
      c.ornLoop = c.ornPos;
    c.noteDelta += byte(c.ornPos + 1);
    c.noise += (-(b & 16)) | b;
    c.ornPos += 2;
    if (b & 64)
      c.ornPos = c.ornLoop;
    if (!(mixer & 64))
      regs[6] = ((c.slide >> 8) + c.noise) & 31;
    int n = std::clamp(s8(c.note + c.noteDelta), 0, 0x55);
    c.tone = (ascNotes[n] + c.deviation + c.slide / 16) & 4095;
    if (c.slideCount) {
      if (s8(c.slideCount) > 0)
        --c.slideCount;
      c.slide = s16(c.slide + c.step);
    }
    if (c.envelope && mode == 2)
      c.amp |= 16;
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
std::unique_ptr<Tracker> openAsc(std::vector<uint8_t> d, bool zero) {
  return std::make_unique<Asc>(std::move(d), zero);
}
} // namespace ay
