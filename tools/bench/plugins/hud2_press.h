// FLvibed design bench - a press into a recorded page scene (bench logic unit 1, 2 Dec 2026: "press a page scene, no game"):
// the page's OWN input (page.h PageInput: its Pad, Wheel and Prompts; for a page of bindings, page.h's bindings and scroll)
// run on the model a scene recorded (page_scene.h), then the page's real view drawn again from the new model. Each press is
// frames of the pad as the shell hands them a page (pagerun::Pad: `pressed` the edges, `held` what is down, the right
// stick's up / down as held bits only), at 60 frames a second, the recipe of tests\unit\pagewalk_test.cpp Press: a press one
// frame down and one up, the stick a push of 0.1 s, a hold its seconds then one frame up.
// What the page asks of the game (pagerun::Act: the runner, the game's window) is recorded, never run: its answer is the
// game's (a later unit: the held engine). What the page reads of the game while it runs is answered from the scene's own model
// (the reads the game made for that frame), named in the result; after the page's focus moved such an answer is the scene's,
// named stale. The mouse (unit 2): a click on one of the view's boxes runs the runtime's own HitClick (pagepad.h Click: an
// action of the page's to the runner, recorded; else the page's Hit hook), a hover lights a box in the redrawn view; the boxes
// are the scene's (what the game's view gave the skin's click box for that frame), by index or under a point; which box lies
// under the game's cursor at an edge or an overlap is the game's hit test (need_game). The pages and their inputs: hud2_press.cpp. This header is the pure part (the input words, the frames), unit
// tested in tests\unit\bench_press_test.cpp; flbench links hud2_press.cpp (the page files compiled in with their game calls
// answered), the window and `flbench do press` ask it through serve.cpp (/api/press).
#pragma once
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace benchpress
{
// XInput's button bits (Xinput.h XINPUT_GAMEPAD_*) and the right stick's in a page's `held` (core\ui\views.h kPagePadRsUp,
// kPagePadRsDown; hud2_press.cpp asserts both sets against their sources).
constexpr unsigned kDU = 0x0001, kDD = 0x0002, kDL = 0x0004, kDR = 0x0008, kL3 = 0x0040, kR3 = 0x0080, kLB = 0x0100, kRB = 0x0200;
constexpr unsigned kA = 0x1000, kB = 0x2000, kX = 0x4000, kY = 0x8000, kRsUp = 0x10000, kRsDown = 0x20000;
constexpr float kDt = 1.0f / 60; // one frame (the walk's recipe; a game's frames vary, the page's rules count seconds)

// One input word: the bits it holds down, for how many frames by default, and the mouse wheel's notches (a page's Wheel).
struct Input
{
    const char* name;
    unsigned bits;
    int frames;
    int wheel;
    const char* what;
};
// The words: the game's verb `page press` (pagerun.h Command: a b x y up down left right) and the walk's inputs.
inline const std::vector<Input>& Inputs()
{
    static const std::vector<Input> k = {
        {"a", kA, 1, 0, "A pressed"},
        {"b", kB, 1, 0, "B pressed (the shell's close: a page takes it only if its Pad does)"},
        {"x", kX, 1, 0, "X pressed"},
        {"y", kY, 1, 0, "Y pressed"},
        {"up", kDU, 1, 0, "D-pad up pressed"},
        {"down", kDD, 1, 0, "D-pad down pressed"},
        {"left", kDL, 1, 0, "D-pad left pressed"},
        {"right", kDR, 1, 0, "D-pad right pressed"},
        {"lb", kLB, 1, 0, "LB pressed"},
        {"rb", kRB, 1, 0, "RB pressed"},
        {"l3", kL3, 1, 0, "the left stick clicked"},
        {"r3", kR3, 1, 0, "the right stick clicked"},
        {"rs_up", kRsUp, 6, 0, "the right stick pushed up for 0.1 s"},
        {"rs_down", kRsDown, 6, 0, "the right stick pushed down for 0.1 s"},
        {"a_hold", kA, 48, 0, "A held 0.8 s (it must do what one press does)"},
        {"wheel_up", 0, 1, 1, "the mouse wheel one notch up"},
        {"wheel_down", 0, 1, -1, "the mouse wheel one notch down"},
        {"wait", 0, 1, 0, "nothing for a frame (with @seconds: that long)"},
        {"click", 0, 1, 0, "the mouse clicks one of the page's boxes (click#<box> or click:<x>:<y>, pixels)"},
        {"hover", 0, 1, 0, "the mouse rests on one of the page's boxes (hover#<box>, hover#-1 none, or hover:<x>:<y>)"},
    };
    return k;
}

// The mouse's words (a click or a hover: on a box of the view's by its index, as the game's `uibtn click <slot>` names the
// skin's box, or on a point, pixels of the scene's screen).
enum Mouse
{
    kNoMouse,
    kClick,
    kHover
};

// A view's box as the scene holds it (page_view.h Hit: pixels, its action and argument).
struct Box
{
    float x0, y0, x1, y1;
    int action, arg;
};
constexpr int kNoBox = -1, kGameHitTest = -2;
// The box under a point, as the skin's click box holds the boxes (modules\hud\src\skinchip.cpp Hot: whole pixels, the top-left
// down, the bottom-right up): its index; kNoBox none of the page's; kGameHitTest a point within a pixel of a box's edge, or in
// two boxes: which one the game's own hit test takes (the boxes are its controls: core\host\uibtn.cpp) is the game's.
inline int BoxAt(const std::vector<Box>& boxes, float x, float y)
{
    int found = kNoBox, n = 0;
    bool edge = false;
    for (size_t i = 0; i < boxes.size(); ++i)
    {
        const Box& b = boxes[i];
        const float x0 = std::floor(b.x0), y0 = std::floor(b.y0), x1 = std::ceil(b.x1), y1 = std::ceil(b.y1);
        if (x < x0 || x >= x1 || y < y0 || y >= y1)
            continue;
        found = static_cast<int>(i), ++n;
        edge = edge || x < x0 + 1 || x >= x1 - 1 || y < y0 + 1 || y >= y1 - 1;
    }
    return n > 1 || (n == 1 && edge) ? kGameHitTest : found;
}
inline const Input* FindInput(const std::string& name)
{
    std::string n;
    for (char c : name)
        n += static_cast<char>(tolower(static_cast<unsigned char>(c)));
    static const std::pair<const char*, const char*> kAlias[] = {{"du", "up"}, {"dd", "down"}, {"dl", "left"}, {"dr", "right"}, {"rsu", "rs_up"}, {"rsd", "rs_down"}};
    for (const auto& a : kAlias)
        if (n == a.first)
            n = a.second;
    for (const Input& in : Inputs())
        if (n == in.name)
            return &in;
    return nullptr;
}

// One step of a sequence: an input, held `frames` (its default, or `@seconds`), `times` over (`*n`).
struct Step
{
    const Input* in = nullptr;
    int frames = 1;
    int times = 1;
    std::string text; // as written, normalised ("down*3", "a@0.8", "click#5", "hover:400:230")
    Mouse mouse = kNoMouse;
    int box = kNoBox;   // by the box's index (click#n / hover#n)
    bool atPoint = false; // or at a point (click:x:y / hover:x:y)
    float x = 0, y = 0;
};
// "click#5", "hover#-1", "click:400.5:230" into `s` (its input, mouse, box or point); false with `err` when it is none.
inline bool ParseMouse(const std::string& name, Step& s, std::string& err)
{
    std::string head = name.substr(0, 5);
    for (char& c : head)
        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    s.in = FindInput(head);
    s.mouse = head == "click" ? kClick : kHover;
    const std::string rest = name.substr(5);
    const bool hover = s.mouse == kHover;
    auto number = [](const std::string& t, double& v) {
        char* end = nullptr;
        v = strtod(t.c_str(), &end);
        return !t.empty() && end && !*end && v > -100000 && v < 100000;
    };
    double a = 0, b = 0;
    if (rest.size() > 1 && rest[0] == '#')
    {
        char* end = nullptr;
        const long n = strtol(rest.c_str() + 1, &end, 10);
        if (!end || *end || n < (hover ? -1 : 0) || n > 63)
            return err = "a box's index is a whole number 0 to 63" + std::string(hover ? " (-1: none)" : "") + ": '" + name + "'", false;
        s.box = static_cast<int>(n);
        s.text = head + "#" + std::to_string(n);
        return true;
    }
    const size_t mid = rest.find(':', 1);
    if (rest.size() > 1 && rest[0] == ':' && mid != std::string::npos && number(rest.substr(1, mid - 1), a) && number(rest.substr(mid + 1), b))
    {
        s.atPoint = true, s.x = static_cast<float>(a), s.y = static_cast<float>(b);
        s.text = head + rest;
        return true;
    }
    return err = "the mouse's words are " + head + "#<box> or " + head + ":<x>:<y> (pixels): '" + name + "'", false;
}
// "down*3, a@0.8 rs_down click#5 hover:400:230" (commas, spaces or semicolons between): false with `err` naming the word that is not one.
inline bool Parse(const std::string& text, std::vector<Step>& out, std::string& err)
{
    out.clear();
    std::string tok;
    auto flush = [&]() -> bool
    {
        if (tok.empty())
            return true;
        Step s;
        std::string name = tok, sec, times;
        const size_t star = name.find('*');
        if (star != std::string::npos)
            times = name.substr(star + 1), name = name.substr(0, star);
        std::string head = name.substr(0, 5);
        for (char& c : head)
            c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
        const bool mouse = (head == "click" || head == "hover") && name.size() > 5;
        const size_t at = name.find('@');
        if (mouse && at != std::string::npos)
            return err = "a click or a hover is one frame: no @seconds ('" + tok + "')", false;
        if (at != std::string::npos)
            sec = name.substr(at + 1), name = name.substr(0, at);
        if (mouse && !ParseMouse(name, s, err))
            return false;
        if (!mouse)
            s.in = FindInput(name);
        if (!s.in || (!mouse && s.in->name == std::string("click")) || (!mouse && s.in->name == std::string("hover")))
            return err = "not an input: '" + name +
                         "' (the inputs: a b x y up down left right lb rb l3 r3 rs_up rs_down a_hold wheel_up wheel_down wait, click#<box> click:<x>:<y> "
                         "hover#<box> hover:<x>:<y>; name@seconds holds, name*n repeats)",
                   false;
        s.frames = s.in->frames;
        if (!sec.empty())
        {
            char* end = nullptr;
            const double v = strtod(sec.c_str(), &end);
            if (!end || *end || !(v > 0) || v > 30)
                return err = "a hold's seconds must be a number over 0, at most 30: '" + tok + "'", false;
            s.frames = static_cast<int>(v * 60 + 0.5);
            if (s.frames < 1)
                s.frames = 1;
        }
        if (!times.empty())
        {
            char* end = nullptr;
            const long n = strtol(times.c_str(), &end, 10);
            if (!end || *end || n < 1 || n > 500)
                return err = "a repeat must be a whole number 1 to 500: '" + tok + "'", false;
            s.times = static_cast<int>(n);
        }
        s.text = (mouse ? s.text : std::string(s.in->name) + (sec.empty() ? "" : "@" + sec)) + (s.times > 1 ? "*" + std::to_string(s.times) : "");
        out.push_back(s);
        tok.clear();
        return true;
    };
    for (char c : text)
    {
        if (c == ',' || c == ';' || c == ' ' || c == '\t' || c == '\n' || c == '\r')
        {
            if (!flush())
                return false;
        }
        else
            tok += c;
    }
    if (!flush())
        return false;
    int presses = 0;
    for (const Step& s : out)
        presses += s.times;
    if (presses > 500)
        return err = "at most 500 presses in one sequence", false;
    return true;
}

// One frame of the pad as a page's Pad gets it, and the wheel's notches that frame.
struct Frame
{
    unsigned pressed = 0, held = 0;
    int wheel = 0;
};
// The frames of one press of a step: `frames` down (the first one's edges pressed; the stick's bits are held only, as the
// shell gives them), then one frame up.
inline std::vector<Frame> FramesOf(const Step& s)
{
    std::vector<Frame> f;
    for (int i = 0; i < s.frames; ++i)
    {
        Frame x;
        x.held = s.in->bits;
        x.pressed = i == 0 ? s.in->bits & 0xFFFF : 0;
        x.wheel = i == 0 ? s.in->wheel : 0;
        f.push_back(x);
    }
    f.push_back(Frame());
    return f;
}

// ---- the press itself (hud2_press.cpp: flbench only)
struct Sent
{
    int action = 0, arg = 0;
    std::string name; // the action's name in the page's table, or what the page called
};
struct StepOut
{
    std::string input;                                      // the step as written
    unsigned taken = 0;                                     // the buttons the page took from the game
    std::vector<Sent> sent;                                 // what it asked of the game (never run here)
    std::vector<std::pair<std::string, std::string>> model; // the page's model fields after it (its ModelOps::Visit, `page model`)
    // "" or the earlier request this step ran after, never answered ("right: filter(1)"): the step ran on a model the game did
    // not change (two `right` send filter 1 twice here; the game would show filter 1, then send 2)
    std::string unanswered;
    // a click / a hover: the box it took ("box 6: action 100 arg 1"; "box 6: no click"), or why none ("none of the page's
    // boxes", "the game's hit test"); "" a press
    std::string mouse;
};
struct Result
{
    bool ok = false;
    std::string error;  // not pressed: why
    std::string page;   // the scene's page id
    std::string how;    // "PageInput" (the page's own hooks) or "bindings" (page.h bindings, the runtime's own walk: pagepad.h)
    std::vector<std::pair<std::string, std::string>> before; // the model fields as the scene recorded them
    std::vector<StepOut> steps;
    std::vector<std::string> prompts;  // the page's prompts after the last step (its Prompts hook / its bindings' words)
    std::vector<std::string> notes;    // the game's reads answered from the scene, named; stale ones said so
    std::vector<std::string> needGame; // what only the game can answer next (each action sent; a read past the scene)
    std::string scene;                 // the scene again with the new model and state (flpage/0): its view draws the result
};
// The pages pressed (their ids); a scene of another page is refused with its reason.
std::vector<std::string> Pages();
// Runs `keys` (Parse's words) on the scene's page and model; the new scene in `out.scene`. `judgeAgainst` (null: none): another
// scene of the page, whose items, hit boxes and holes the new scene carries, so its view is compared with that one's.
bool Press(const std::string& sceneText, const std::string& keys, Result& out, const std::string* judgeAgainst = nullptr);
// The result as JSON members (no braces): "page", "how", "before", "steps", "prompts", "notes", "need_game".
std::string JsonMembers(const Result& r);
} // namespace benchpress
