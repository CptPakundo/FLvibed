// The classic drawer fed by control records (audit 326_ unit E1, 332_): the controls a frame of the silent engine's UI trace drew
// (B1's records: core\game\uitrace.h) with the model file each one's holder loaded (the engine's report, core\host\engine.cpp),
// built natively from the install's own files (model.h) and drawn off screen (cmd.h's Render). Text, icons and the 3D views are
// not drawn here (units C2, E2): a picture from it is "native, not proven" (326_ N5). No game, no picture from the game.
// Defined in classic.cpp (the bench's Direct3D 9 translation unit); this header needs no device header.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace classic
{
struct RecordControl
{
    std::string name, model; // the control's name, the model file its holder (+0x80) loaded (relative to DATA)
    float m[12] = {};        // its frame matrix (+0x3C: 3 x 3, then the translation), as the record says
    float pos[3] = {};       // its position (+0xA8)
};

class RecordDrawer
{
  public:
    // The install (its folder holding EXE\ and DATA\), the session's model load order (the report's `l` lines), the size.
    bool Open(const std::string& install, const std::vector<std::string>& loadOrder, int w, int h, std::string& error);
    // Each control's art in the order given, over a flat backdrop (0x00RRGGBB); `report` names what could not be built.
    bool Draw(const std::vector<RecordControl>& controls, uint32_t clear, std::vector<uint32_t>& bgra, std::string& report);
    int Width() const;
    int Height() const;

  private:
    struct Impl;
    std::shared_ptr<Impl> impl_;
};
} // namespace classic
