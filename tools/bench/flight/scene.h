// What one picture of the flight HUD shows, in `flbench core`'s own options (tools\bench\h2core.cpp says what each means): the
// model and its moment, the looks, the house, the equipment, the stand-in, what lies behind. No option: the HUD as the game
// draws it, every part in its shipped look; an option swaps a part or takes it away. One language for every caller (the
// command, the decisions' check). The command's other options say what is written or measured of it: those are not here.
#pragma once
#include "../../../modules/hud/src/h2/h2_arch12.h"
#include "../../../modules/hud/src/h2/h2_comm.h"
#include "../../../modules/hud/src/h2/h2_edges.h"
#include "../../../modules/hud/src/h2/h2_frame.h"
#include "../../../modules/hud/src/h2/h2_hudlook.h"
#include "../../../modules/hud/src/h2/h2_input.h"
#include "../../../modules/hud/src/h2/h2_lb.h"
#include "../../../modules/hud/src/h2/h2_middle.h"
#include "../../../modules/hud/src/h2/h2_rules.h"
#include "../../../modules/hud/src/h2/h2_damage.h"
#include "../../../modules/hud/src/h2/h2_sphere.h"
#include "../../../modules/hud/src/h2/h2_travel.h"
#include "../../../modules/hud/src/h2/h2_winlook.h"
#include "../h2timeline.h"
#include "../kitlist.h"

#include <functional>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace flight
{
// the options as given
struct Ask
{
    struct Look // a part whose look is data: its file (none: the shipped one), which look of it (none: the approved one, the first)
    {
        std::string file, key;
    };
    std::vector<std::string> models; // their texts one after the other
    std::string given;               // a model handed as text by its caller, no file (the Live place's): after the files' texts
    std::string before, timeline;
    float at = -1; // seconds into the timeline
    std::string backdrop, reference;
    Look middle, travel, lb, edges, arch12, sphere, windows, damage, layout;
    std::set<std::string> without; // --without: the parts taken away (scene.cpp kParts, "patterns")
    std::vector<std::pair<int, std::string>> pictures; // a host texture's stand-in: its id, its file
    std::string house, ship, hudHouse, shipHouses;
    std::string draft; // --draft <name>: tools\bench\drafts\<name>\'s lines over the shipped look files of the same name
    std::map<std::string, std::string> lookDrafts; // --look-draft <look file's name>=<file>: that look file's draft read from this
                             // file in place of the draft's own (the drafts' writer tries an edit before it writes it: placeset.cpp)
    bool houseSet = false, shipSet = false;
    int situation = -1;
    std::vector<std::string> fail;
    std::vector<h2::PadCommand> pad;
    kitlist::LookAsk equip;
    std::string motif;
    std::vector<std::pair<std::string, std::string>> roles; // a type role's name, the voice tried
    bool standIn = false;
    float lineAhead = 0; // --line-ahead <m>: a navigation line so long, straight ahead (LineAhead)
    float standAt = 0.4f; // the picture's moment, seconds after the stand-in's show edge
};

// read whole: files open, refusals said. Not copied (a frame's FrameIn points into it)
struct Scene
{
    Ask ask;
    std::string text; // the models' texts as one (a timeline's facts are laid over it)
    h2::Model model, before;
    bool situationSaid = false; // by the model, --situation or the timeline: else the game's rule picks it (h2_rules.h RulesFill)
    size_t unknown = 0;   // the model's facts no file names
    bool nothing = false; // its model is meant to draw nothing: its header's line "# draws: nothing" (the model laid last)
    benchtimeline::Timeline line;
    h2::Look look = h2::BaseLook(); // with --wash's tries; the house dresses it as any
    h2::StandIn standIn;
    const h2::HudLook hud; // the whole-HUD look (h2_hudlook.h), as the game draws it
    h2::MiddleLook middle;
    h2::TravelLook travel;
    h2::LbLook lb;
    h2::EdgesLook edges;
    h2::ArchFinLook arch12;
    h2::SphereLook sphere;
    h2::WinLook windows;
    h2::DamageLook damage;
    h2::Layout layout; // where every element stands (layout.tsv; --without layout: none, no frame)
    std::string looksSaid, shipSaid, lineSaid, behindSaid; // the report's lines
    std::string notShipped; // ",<part>=<look>" of each part whose look was asked, ",without=<part>+.." of those taken away
    std::string looksText;  // every look file's text as read (a draft's lines under it): what a held picture's key takes of the looks

    Scene() = default;
    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;
};

constexpr const char* kGivenModel = "(the model handed in as text)"; // Ask::given's name in what is said
// the first model's name, as the report and a refusal say it
inline std::string ModelName(const Ask& a) { return !a.models.empty() ? a.models.front() : a.given.empty() ? std::string("(none)") : std::string(kGivenModel); }

// a look file as the game ships it, by its name: modules\hud\data\looks\<name>.tsv
std::string LookFile(const std::string& name);
// its text, and the asked draft's lines under it when that has a file of the same name (`draft`: that file, "" none).
// `shipped` false: `file` is another file than the shipped one (a draft stands over that alone)
bool LookText(const Ask& a, const std::string& file, bool shipped, std::string& text, std::string& draft, std::string& why);

enum class Took
{
    NotMine, // not an option of a scene
    Yes,
    Refused // `why`
};
// one option into `s.ask`; `next` gives its value (the argument after it, "" at the end)
Took SceneOption(Scene& s, const std::string& option, const std::function<std::string()>& next, std::string& why);
// a timeline with another history of the frames asked too: refused (here, and by the command's own clip)
constexpr const char* kTimelineAlone = "--timeline is the still's own history: not with --middle-clip, --standin or --before";
// what was asked, read: 0, else flbench core's exit code (1 arguments, 2 a model) and `why`. The models' texts stand one after the
// other, a fact named twice refused; one whose header says "# over: its facts in place of the others'" is laid over those before it
int ReadScene(Scene& s, std::string& why);
} // namespace flight
