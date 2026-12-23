// The bench's one way from frames to a film (OW 2371: no picture a frame on the disk): each frame's pixels go straight into
// ffmpeg's input, 60 a second, HEVC by the graphics card (tagged hvc1, so browsers and phones play it); where it refuses a size, H.264
// by the card, then libx264 (film.cpp kCoders, tried once a size). Used by `flbench core --film`
// (--middle-clip, --standin-clip), `flbench world film | clip`, `flbench scene --clip` and `flbench sheet --clips`. Compiled in the
// program (situation.cpp); HUD 2's library imports it.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstdint>
#include <string>
#include <vector>

namespace benchfilm
{
constexpr int kRate = 60; // pictures a second, whatever rate the frames come at

class Film
{
public:
    Film();
    ~Film(); // (closed: what it holds is a whole film)
    Film(const Film&) = delete;
    Film& operator=(const Film&) = delete;

    // <file>.mp4; outW, outH: its size (0: the frames' own). ffmpeg starts with the first frame. false: not an .mp4, no ffmpeg on PATH
    bool Open(const std::string& mp4, int outW, int outH, std::string& why);
    bool On() const;
    // is the moment `t` (seconds, rising) one the film takes? Asked before a frame is drawn or read back, so the others are not
    bool Due(double t) const;
    // the frame at `t`: 0xAARRGGBB rows top down, its alpha not looked at; a gap longer than a picture holds the one before
    bool Add(double t, const uint32_t* px, int w, int h, std::string& why);
    // the film finished; false: ffmpeg failed (its own words in `why`) or no frame came. What was made: Said()
    bool Close(std::string& why);
    const std::string& Said() const;

private:
    bool Start(int w, int h, std::string& why);
    bool Write(std::string& why);
    std::string mp4, exe, said, coder;
    HANDLE proc = nullptr, pipe = nullptr;
    int outW = 0, outH = 0, w = 0, h = 0;
    long long count = 0; // pictures written
    double t0 = 0;
    std::vector<uint32_t> last; // the picture that stands
};
} // namespace benchfilm
