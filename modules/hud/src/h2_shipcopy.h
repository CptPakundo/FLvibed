// THE OWN SHIP WHILE DOCKED, as a model of ours: a base's rooms show the player's ship in some and have none in the others (the bar), so a
// page that shows it (h2_livecells.cpp, kCellOwn) loads the same files the game would - the ship's model, and of each thing mounted on it
// its own, hung where the ship's file has that hardpoint - and draws them by the engine's shared draw (modelslot.h). The room's ship, what
// is mounted and what is paid know nothing of it. Given back with the picture it is for; made anew in another world (modelslot's rule) and
// when the ship or what hangs on it is another.
// Game thread only.
#pragma once
#include "common.h"
#include "modelslot.h"

#include <memory>
#include <string>
#include <vector>

namespace h2shipcopy
{
struct Thing // one model of it: the ship itself first, then each mounted thing that has one
{
    int inst = -1;            // its engine instance
    u32 arch = 0, place = 0;  // its archetype; the hardpoint it hangs on (flhash::CreateId), 0 the ship itself
    bool gun = false;
};
class Copy
{
  public:
    Copy() = default;
    ~Copy() { Free(); }
    Copy(const Copy&) = delete;
    Copy& operator=(const Copy&) = delete;
    // Every frame the copy is kept, whether its picture is made then or not: in another world its models are given back (modelslot's rule)
    void Frame();
    // The player's ship as it is now; null: Things() has it, else why not. `waits`: its files are being read, ask again in the next frame
    const char* Step(const modelslot::Engine& e, bool& waits);
    const std::vector<Thing>& Things() const { return things_; }

  private:
    struct alignas(16) Holder
    {
        unsigned char at[modelslot::kHolderSize] = {};
    };
    void Free();
    std::string of_;                               // the ship and what hangs on it, as made
    std::vector<std::unique_ptr<Holder>> holders_; // (the engine's: they stay where they are)
    std::vector<Thing> things_;
    modelslot::World world_;
    const char* why_ = nullptr; // `of_` cannot be made
};
} // namespace h2shipcopy
