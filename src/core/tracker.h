#pragma once
#include "engine.h"
#include <memory>
namespace ay {
// Register source for one AY chip, stepped once per interrupt by the native
// tracker players.
struct Tracker {
  Song song;
  std::array<uint8_t, 14> regs{};
  std::vector<std::pair<int, int>> writes;
  // Voices whose tone period restarts on the next chip tick (FTC 1.08's full
  // retrigger): AY_Emul sets the chip's counter, which no register can do.
  std::array<bool, 3> restart{};
  virtual ~Tracker() = default;
  virtual std::unique_ptr<Tracker> clone() const = 0;
  // False at the end of the first play; otherwise writes holds the interrupt.
  virtual bool frame() = 0;
  virtual uint64_t duration(uint64_t budget = 3000000) const;
  void write(int r, int v) {
    regs.at(r) = uint8_t(v);
    writes.emplace_back(r, uint8_t(v));
  }
};
// Fixed-width module text up to its first NUL, trailing spaces removed.
std::string text(const std::vector<uint8_t> &, size_t, size_t);
// Lower-case extensions, dot included, of every format openTracker plays.
const std::vector<std::string> &trackerExtensions();
// Null when the extension has no tracker player.
std::unique_ptr<Tracker> openTracker(std::vector<uint8_t>, const std::string &);
std::unique_ptr<Tracker> openAsc(std::vector<uint8_t>, bool zero);
std::unique_ptr<Tracker> openStp(std::vector<uint8_t>);
std::unique_ptr<Tracker> openSqt(std::vector<uint8_t>);
std::unique_ptr<Tracker> openPsc(std::vector<uint8_t>);
std::unique_ptr<Tracker> openPt1(std::vector<uint8_t>);
std::unique_ptr<Tracker> openFtc(std::vector<uint8_t>);
std::unique_ptr<Tracker> openFls(std::vector<uint8_t>);
std::unique_ptr<Tracker> openGtr(std::vector<uint8_t>);
std::unique_ptr<Tracker> openFxm(std::vector<uint8_t>);
std::unique_ptr<Tracker> openPsm(std::vector<uint8_t>);
} // namespace ay
