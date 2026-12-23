// HUD 2's test verbs: `hud2 ...` (hud2.h Command): the flight HUD's (`core`), the model's (`range`, `marks`, `sim`, ...), the
// reticle's and the threat sphere's facts, and the state line. What they read of
// the game's side is named in hud2_command.h.
#include "hud2.h"

#include "archlook.h"
#include "dimouse.h"
#include "extras/extras.h"
#include "game/fl.h"
#include "game/gamemode.h"
#include "game/deckmode.h"
#include "game/nnwin.h"
#include "game/room.h"
#include "pages/mp/chatline_page.h"
#include "pages/pagerun.h"
#include "ui/winplates.h"
#include "game/modslots.h"
#include "game/aim.h"
#include "game/apmode.h"
#include "ui/views.h"
#include "ui/hud_door.h" // (FlightHud: the one rule)
#include "flexe.h"
#include "ui/flufaware.h" // FLUF's windows: the parts under them step back
#include "game/ai.h"
#include "game/flicons.h"
#include "game/flight.h"
#include "game/hudinfo.h"
#include "game/coreframe.h"
#include "game/prof.h"
#include "game/render.h"
#include "game/shipname.h"
#include "game/space.h"
#include "game/promptshow.h"
#include "game/hudwake.h"
#include "game/indicators.h"
#include "game/hostcalls.h"
#include "game/screens/mpchat_screen.h"
#include "hudhost.h"
#include "hud2_click.h"
#include "hud2_comm.h"
#include "hud2_frame.h"
#include "hud2_impl.h"
#include "hudparts_off.h"
#include "hud2_record.h"
#include "hud2_state_io.h" // (WriteLine: the threat facts' trace)
#include "hud2_sim.h"
#include "hud2_data.h"
#include "ui/runclock.h"
#include "ui/subsbox.h"
#include "ui/talk.h"
#include "h2_dock.h"
#include "h2_dockcam.h"
#include "h2_game.h"
#include "h2_gamefill.h" // (SizeSameAs: its HudSizeOf)
#include "h2_livecells.h"
#include "h2_reads.h"
#include "h2_navread.h"
#include "h2/h2_elements.h"
#include "h2/h2_input.h" // (PerformFilter: the list's filter, one action)
#include "h2/h2_text.h"
#include "hud_bus.h"
#include "hudvis.h"
#include "log.h"
#include "safemem.h"
#include "settings_bus.h"
#include "str.h"
#include "text.h"
#include "ui/ease.h" // (GlideAnchor)
#include "ui/hud_rows.h"
#include "ui/ui.h"
#include "ui/uiopt.h"
#include "ui/typeblock.h"
#include "uiskin.h"
#include "chatline.h"

#include <sstream>
#include <utility>
#include "hud2_command.h"

// (ASCII only: the build reads the sources as cp1252, non-ASCII text goes in as \u escapes)
namespace hud2
{
using namespace hud2kit;

// hud2 reticle [facts] | trace <frames> <file> | reset: the facts now (every field), the cost, the counts since the flight
// began; a trace of the next frames (one tab-separated line each); the counts and cost from zero.
static std::string ReticleCommand(std::istream& in)
{
    std::string what;
    in >> what;
    reticlerules::Carry& c = g_reticleCarry;
    if (what == "trace")
    {
        int frames = 0;
        std::string file;
        in >> frames;
        std::getline(in >> std::ws, file);
        if (frames <= 0 || file.empty())
            return "usage: hud2 reticle trace <frames> <file>";
        g_reticleStat.file.close();
        g_reticleStat.file.open(file, std::ios::out | std::ios::trunc);
        if (!g_reticleStat.file)
            return "hud2 reticle trace: cannot write " + file;
        g_reticleStat.file << "t\tflying\thull\tshield\tup\thull_max\tshield_max\tpower\tspeed\tthrottle\tkill_rev_burn\tboost\tcruise"
                              "\tcharge\tmissiles\ttail\treports\tkey\tguns sub:firing shot\tlaunchers sub:kind:ammo:launched"
                              "\thits band:loss:points:reported:side\treads sub:timer:ammo\n";
        g_reticleStat.left = frames;
        return "hud2 reticle trace " + std::to_string(frames) + " frames to " + file;
    }
    if (what == "reset")
    {
        c.shots = c.launches = c.hits = c.drains = c.reports = c.frames = 0;
        g_reticleStat.sum = g_reticleStat.max = 0, g_reticleStat.frames = 0;
        return "hud2 reticle: counts and cost reset";
    }
    if (!what.empty() && what != "facts")
        return "usage: hud2 reticle [facts] | trace <frames> <file> | reset";
    const reticlemodel::Model& m = g_reticle;
    std::ostringstream o;
    o << "reticle flying=" << m.flying << " hull=" << m.hull << " shield=" << m.shield << " up=" << m.shieldUp << " hull_max="
      << m.hullMax << " shield_max=" << m.shieldMax << " power=" << m.power << " speed=" << m.speed << " throttle=" << m.throttle
      << " kill=" << m.kill << " reverse=" << m.reverse << " burner=" << m.burner << " boost=" << m.boost << " cruise=" << m.cruise
      << " charge=" << m.charge << " charge_left=" << m.chargeLeft << " cruise_wait=" << m.cruiseWait << " missiles=" << m.missiles
      << " tail=" << m.tail << " mounts=" << m.mountsRead << " key ship=" << m.key.ship << " shield=" << m.key.shield
      << " engine=" << m.key.engine << " thruster=" << m.key.thruster << " weapons=";
    for (int i = 0; i < m.key.nWeapons; ++i)
        o << (i ? "," : "") << m.key.weapons[i];
    float cap = 0, rate = 0;
    ai::PowerPlant(cap, rate);
    o << " power_plant=" << cap << "/" << rate << "s";
    o << " | counts frames=" << c.frames << " shots=" << c.shots << " launches=" << c.launches << " hits=" << c.hits
      << " drains=" << c.drains << " reports=" << c.reports << " | cost_ms avg="
      << (g_reticleStat.frames ? g_reticleStat.sum / g_reticleStat.frames : 0.0) << " max=" << g_reticleStat.max
      << " over=" << g_reticleStat.frames;
    for (int i = 0; i < m.nGuns; ++i)
        o << " | gun " << m.guns[i].arch << " sub=" << m.guns[i].sub << " draw=" << m.guns[i].draw << " active=" << m.guns[i].active
          << " firing=" << m.guns[i].firing;
    for (int i = 0; i < m.nLaunchers; ++i)
        o << " | launcher " << m.launchers[i].arch << " sub=" << m.launchers[i].sub << " kind=" << static_cast<int>(m.launchers[i].kind)
          << " ammo=" << m.launchers[i].ammo;
    return o.str();
}

// hud2 threat [facts] | trace <frames> <file> | reset: the facts now, the cost and the counts since the flight began; a
// trace of the next frames (one threatmodel::Frame a line, the lists' JSON: the offline checks read it back); the counts
// and cost from zero.
static std::string ThreatCommand(std::istream& in)
{
    std::string what;
    in >> what;
    threatrules::Carry& c = g_threatCarry;
    g_threatStat.cycles = true; // (a test reads the cost: the thread's cycles are counted from now)
    if (what == "trace")
    {
        int frames = 0;
        std::string file;
        in >> frames;
        std::getline(in >> std::ws, file);
        if (frames <= 0 || file.empty())
            return "usage: hud2 threat trace <frames> <file>";
        g_threatStat.file.close();
        g_threatStat.file.open(file, std::ios::out | std::ios::trunc);
        if (!g_threatStat.file)
            return "hud2 threat trace: cannot write " + file;
        g_threatStat.left = frames;
        return "hud2 threat trace " + std::to_string(frames) + " frames to " + file;
    }
    if (what == "reset")
    {
        c.frames = c.reports = c.lit = c.unpaired = c.bumps = c.noSource = c.notHere = c.lost = c.launches = c.arrivals = 0;
        c.speedGame = c.speedClosing = c.speedGuess = 0;
        c.falls = c.fallsUntied = c.fallsLate = c.reportsStale = 0, c.fallPoints = c.givenPoints = 0;
        c.fire = threatrules::Carry::Fire();
        g_threatStat.sum = g_threatStat.max = 0, g_threatStat.frames = 0;
        g_threatStat.cycSum = g_threatStat.cycMax = g_threatStat.cycWall = 0, g_threatStat.cycles = true;
        return "hud2 threat: counts and cost reset";
    }
    if (what == "rounds") // TEST ONLY: each followed round's end (threat_rules.h Carry::Ended), on / off / dump (clears)
    {
        std::string how;
        in >> how;
        if (how == "on" || how == "off")
            return c.logRounds = how == "on", c.log.clear(), "hud2 threat rounds " + how;
        std::ostringstream o;
        o.setf(std::ios::fixed), o.precision(3);
        o << "threat rounds log=" << c.logRounds << " ended=" << c.log.size();
        for (const threatrules::Carry::Ended& e : c.log)
            o << "\n" << e.at << " owner=" << e.owner << " how=" << e.how << " passed=" << e.passed
              << " expired=" << e.expired << " closest=" << e.closest << " miss=" << e.miss << " t=" << e.t << " travel=" << e.travel
              << " speed=" << e.speed << " left=" << e.left << " dist=" << e.dist;
        c.log.clear();
        return o.str();
    }
    if (!what.empty() && what != "facts")
        return "usage: hud2 threat [facts] | trace <frames> <file> | reset | rounds on|off|dump";
    const threatmodel::Model& m = g_threat;
    const threatscreen::Stat& s = threatscreen::LastStat();
    std::ostringstream o;
    o << "threat flying=" << m.flying << " cam_ok=" << m.camOk << " camera=" << m.camera << " cam_ptr=0x" << std::hex << s.camera
      << " cam_set=0x" << s.cameraSet << std::dec << " ship_radius=" << m.shipRadius << " scan_range=" << m.scanRange
      << " scanner_read=" << s.scannerRead << " scanner_arch=" << s.scannerArch << " host_call=" << s.hostCall
      << " threats=" << m.threats.size() << " reports=" << m.reports << " unpaired=" << m.unpaired << " | counts frames=" << c.frames
      << " reports=" << c.reports << " lit=" << c.lit << " unpaired=" << c.unpaired << " bumps=" << c.bumps << " no_source=" << c.noSource
      << " not_here=" << c.notHere << " lost=" << c.lost << " launches=" << c.launches << " arrivals=" << c.arrivals << " tti_game=" << c.speedGame
      << " tti_closing=" << c.speedClosing << " tti_guess=" << c.speedGuess << " report_seq=" << c.reportSeq << " falls=" << c.falls
      << " falls_untied=" << c.fallsUntied << " falls_late=" << c.fallsLate << " reports_stale=" << c.reportsStale
      << " fall_points=" << c.fallPoints << " given_points=" << c.givenPoints << " | cost_ms avg="
      << (g_threatStat.frames ? g_threatStat.sum / g_threatStat.frames : 0.0) << " max=" << g_threatStat.max
      << " over=" << g_threatStat.frames;
    // the most cycles in one frame as ms at the frames' own cycles per wall ms (preemption only lengthens the wall: this
    // errs high), and how often the objects' list was read in full
    const double perMs = g_threatStat.cycWall > 0 ? g_threatStat.cycSum / g_threatStat.cycWall : 0;
    o << " cpu_max_ms=" << (perMs > 0 ? g_threatStat.cycMax / perMs : 0.0) << " full_reads=" << s.fullReads << "/" << s.frames;
    // the "firing at us" reader since the flight began (threat_rules.h "the rounds"): rounds toward the player and how each
    // ended, the passed ones by closest approach beyond the ship's radius, the rounds walked a frame
    const threatrules::Carry::Fire& f = c.fire;
    o << " | rounds aimed=" << f.aimed << " friendly=" << f.friendly << " followed=" << f.followed << " hit=" << f.hit
      << " near_misses=" << f.nearMisses << " other=" << f.other << " passed=" << f.passed << " expired=" << f.expired
      << " breaks=" << f.breaks << " no_life=" << f.noLife << " unlisted=" << f.unlisted << " held=" << c.rounds.size() << " bands=" << f.bands[0]
      << "," << f.bands[1] << "," << f.bands[2] << "," << f.bands[3] << "," << f.bands[4] << " frames=" << f.frames
      << " walked_avg=" << (f.frames ? f.walked / f.frames : 0.0) << " walked_max=" << f.mostWalked << " near_max=" << f.mostNear;
    for (const threatmodel::Threat& t : m.threats)
        o << " | " << (t.missile ? "missile " : "ship ") << t.id << " dist=" << t.dist << " radius=" << t.radius
          << " targets=" << t.targets << " firing=" << t.firing << " hits=" << t.hits << " launched=" << t.launched
          << (t.missile ? " tti=" + std::to_string(t.tti) + " owner=" + std::to_string(t.owner)
                        : " closing=" + (t.closingOk ? std::to_string(t.closing) : std::string("unread")) +
                              " reach=" + std::to_string(t.reach) + " arrived=" + std::to_string(t.arrived) +
                              " hit_shield=" + std::to_string(t.hitShield) + " hit_hull=" + std::to_string(t.hitHull) +
                              " rounds=" + std::to_string(t.rounds) + " rounds_near=" + std::to_string(t.roundsNear) +
                              " near_misses=" + std::to_string(t.nearMisses) + " missiles=" + std::to_string(t.missiles) +
                              " since_shot=" + std::to_string(t.sinceShot) + " firing_at=" + std::to_string(t.firingAt));
    return o.str();
}

std::string Command(std::istream& in)
{
    std::string what;
    in >> what;
    // ---- THE FLIGHT HUD'S TEST VERBS, all of them (TEST ONLY: none is a way to turn a part on - HUD 2 draws every approved
    // part; each default is the game as it is; a new one names the unit that removes it):
    //   hud2 core                            1: the flight HUD is the one drawn (HUD 2 selected; the worlds' and nets' word for it)
    //   hud2 core status                     the parts' looks, what is off and why, the last frame's elements, cost and boxes
    //   hud2 core look <part> <file> [key] | default   another look of middle|travel|lb|edges|arch|sphere|windows|...|layout for a design picture
    //   hud2 core fail <row,...> | off       elements failing: off after half a second, their game pieces back (kCarried)
    //   hud2 core facts <file> | off         standing facts laid over the model: the one staging of a state (h2_game.h SetFacts)
    //   hud2 core hit | disrupt | sitrule    a moment that runs on a clock staged where the game cannot (h2_game.h). These and
    //                                        `facts` end with bench plan packages 2-3: the bench holds and edits states itself
    //   hud2 core hudnow [reset]             the whole-HUD look's colours of the last frame
    //   hud2 core clockpin on|off|step <s>   its clock held / stepped (same-moment pictures, clips)
    //   hud2 core talk                       the posted lines (core\ui\talk.h)
    //   hud2 core trace ...                  the next frames' cost lines and models (h2_game.h Trace)
    //   hud2 core dock ...                   the docked pages (h2_dock.h); plan_050 unit 13's step that answers a press removes it
    //   hud2 core press <x> <y> | pad up|down|select    input handed to the action boundary, performed and answered
    //   hud2 sense state|forget              the sensor-range rule's carry; its known set emptied
    //   hud2 model [from <line>]             the drawn frame's model as text (none drawn: says so); `from`: the kept text from that line on
    if (what == "foot") // hud2 foot: who fights on the player's side, and what is in his weapons' range (h2_reads.cpp FootSay)
        return FootSay();
    if (what == "sense")
    {
        std::string v;
        in >> v;
        return h2game::SenseSay(v);
    }
    if (what == "core")
    {
        std::string v;
        if (!(in >> v))
            return "hud2 core " + std::to_string(FlightHud() ? 1 : 0);
        if (v == "status")
            return "hud2 core " + std::to_string(FlightHud() ? 1 : 0) + " why=\"" + g_coreWhy + "\"\n" + h2game::Status();
        if (v == "jobs") // (the looks worker's last jobs and what waited for them: archlook.h Jobs)
        {
            std::string a;
            in >> a;
            return archlook::Jobs(a == "clear");
        }
        if (v == "dock")
            return h2dock::Command(in);
        if (v == "cam")
            return h2dockcam::Command(in);
        if (v == "nav") // (the navigation line: what it is made of and its costs, h2_navread.h; `nav reset`: its counts start again after)
        {
            std::string a;
            in >> a;
            return h2nav::Say(a == "reset");
        }
        if (v == "look" || v == "fail")
        {
            std::string a, file, key;
            in >> a >> file >> key;
            return v == "look" ? h2game::SetLook(a, file, key) : h2game::StageFail(a);
        }
        if (v == "hang") // (TEST ONLY: a job that hangs that long on the looks worker, the deadline's proof: archlook.h Works; tools\test\harness\hud_hang.ps1)
        {
            float s = 0;
            if (!(in >> s) || !(s > 0 && s <= 600))
                return "usage (TEST ONLY): hud2 core hang <seconds, at most 600>";
            const DWORD ms = static_cast<DWORD>(s * 1000);
            return archlook::Read("a hang (test)", [ms](const reticlelook::Files&) { Sleep(ms); }) ? "hud2 core hang " + std::to_string(ms) + " ms" : "the worker takes no job";
        }
        if (v == "trace") // (the next frames' cost lines and models: h2_game.h Trace; the rest of the line a file's path)
        {
            std::string t, rest;
            in >> t;
            std::getline(in, rest);
            const size_t s = rest.find_first_not_of(" \t");
            return h2game::Trace(t, s == std::string::npos ? std::string() : rest.substr(s));
        }
        if (v == "facts") // (TEST ONLY: facts laid over the model each flight frame, h2_game.cpp SetFacts; default off)
        {
            std::string file;
            in >> file;
            return h2game::SetFacts(file);
        }
        if (v == "hit") // (TEST ONLY: one fall staged into the next frame, the whole-HUD look's hits clock; off: its loss given back)
        {
            std::string share, placed;
            int band = 0;
            in >> share >> band >> placed;
            const float s = strtof(share.c_str(), nullptr);
            return h2game::StageHit(share == "off" ? 0 : s > 0 ? s : -1, band, placed == "placed");
        }
        if (v == "sitrule") // (TEST ONLY: the situation rule's holds, h2\h2_situation.h SitRule; default 4 and 0)
        {
            float fight = -1, danger = -1;
            in >> fight >> danger;
            return h2game::SetSitRule(fight, danger);
        }
        if (v == "disrupt") // (TEST ONLY: a cruise disruption's run-down staged on the arch, <seconds> | off)
        {
            float s = 0;
            in >> s;
            return h2game::StageDisrupt(s);
        }
        if (v == "hudnow") // (TEST ONLY: the whole-HUD look's colours of the last frame)
        {
            std::string a;
            in >> a;
            return h2game::HudNowReply(a == "reset");
        }
        if (v == "clockpin") // (TEST ONLY: HUD 2's clock held at this reading / free again; default off)
            return ClockPin(in);
        if (v == "talk") // (the box: the top slot and the side chat, each line's class, age and live seconds)
        {
            const double now = talk::box.Now();
            std::string s = std::string("hud2 core talk core=") + (talk::box.core ? "1" : "0") + " side=" + std::to_string(talk::box.side.size()) +
                            " top=" + (talk::box.hasTop ? "1" : "0") + "\n";
            auto line = [&](const char* tag, const talk::Line& l) {
                char b[160];
                snprintf(b, sizeof b, "%s cls=%d rel=%d from=%u age=%.2f live=%.2f portrait=%d own=%d rgb=%06X ", tag, l.cls, l.rel, l.from,
                         now - l.start, l.live, l.portrait ? 1 : 0, l.own ? 1 : 0, l.rgb & 0xFFFFFFu);
                s += b + str::Narrow(l.name) + ": " + str::Narrow(l.text) + "\n";
            };
            if (talk::box.hasTop)
                line("top", talk::box.top);
            for (const talk::Line& l : talk::box.side)
                line("side", l);
            char b[120]; // (the Neural Net panel's line)
            snprintf(b, sizeof b, "nn core=%d has=%d sev=%d age=%.2f live=%.2f ", talk::box.nnCore ? 1 : 0, talk::box.hasNn ? 1 : 0,
                     talk::box.nn.severity, now - talk::box.nn.start, talk::box.nn.live);
            return s + b + str::Narrow(talk::box.nn.text) + "\n";
        }
        h2::InputEvents ev;
        if (v == "press")
        {
            h2::Press p;
            if (!(in >> p.x >> p.y))
                return "usage: hud2 core press <x> <y>";
            ev.presses.push_back(p);
        }
        else if (v == "pad")
        {
            std::string c;
            in >> c;
            const h2::PadCommand k = c == "up" ? h2::PadCommand::Up : c == "down" ? h2::PadCommand::Down : c == "select" ? h2::PadCommand::Select : h2::PadCommand::None;
            if (k == h2::PadCommand::None)
                return "usage: hud2 core pad up|down|select";
            ev.pad.push_back(k);
        }
        else
            return "usage: hud2 core [status | look ... | fail ... | hang ... | facts ... | hit ... | disrupt ... | sitrule ... | hudnow | clockpin ... | talk | "
                   "trace ... | jobs [clear] | live ... | dock ... | press <x> <y> | pad up|down|select]";
        if (!FlightHud())
            return "hud2 core is off";
        return h2game::Input(g_coreModel, ev);
    }
    static h2text::Parts modelParts;
    if (what == "model") // TEST ONLY hud2 model [from <line>]: HUD 2's new model of this frame as text (ModelText)
        return modelParts.Answer(in, ModelText);
    if (what == "on" || what == "off" || what == "auto")
    {
        g_force = what == "on" ? 1 : what == "off" ? 0 : -1;
        return "hud2 " + what;
    }
    // TEST ONLY hud2 range [<id>]: the surface range's read now (hudinfo::SurfaceProbe: beside the other radius and position
    // sources and the game's own target record) for the target or <id>, the last frame's table (hud2_data.cpp Ranges) and the
    // texts HUD 2 drew from it
    if (what == "range")
    {
        u32 id = 0;
        if (!(in >> id))
            id = fl::TargetId();
        std::ostringstream o;
        o << "hud2 range\n" << hudinfo::SurfaceProbe(id);
        // the game's own record of it (indicators.h: the centre-of-mass distance 0x4ECFD0 stored) and the label 0x4EEF50 makes
        // of it with the reader's radius: (int)distance - radius, never under 0
        {
            indicators::Mark marks[64];
            const int n = indicators::Read(marks, 64);
            surfacerange::Range r;
            hudinfo::SurfaceRange(id, r);
            bool found = false;
            for (int i = 0; i < n && !found; ++i)
                if (marks[i].id == id)
                {
                    found = true;
                    const float label = static_cast<float>(static_cast<int>(marks[i].distance)) - r.radius;
                    o << " | game_record=" << marks[i].distance << " game_label=" << (label > 0 ? static_cast<int>(label) : 0);
                }
            if (!found)
                o << " | game_record none (of " << n << ")";
        }
        o << "\nframe:";
        for (const surfacerange::Range& r : g_ranges)
            o << " [" << r.id << (r.ok ? "" : " unread") << " surface=" << r.surface << " closing=" << (r.closingOk ? "" : "unread:")
              << r.closing << " trend=" << surfacerange::Trend(r) << "]";
        o << "\nhud2: target=" << g_m.targetId << " dist=\"" << text::Utf8(g_m.tDist) << "\"";
        for (int i = 0; i < g_m.nThreats && i < 24; ++i)
            o << " [" << g_m.threats[i].id << " \"" << text::Utf8(g_m.threats[i].dist) << "\"]";
        return o.str();
    }
    if (what == "reticle") // hud2 reticle [facts] | trace <frames> <file> | reset: the holographic reticle's facts
        return ReticleCommand(in);
    if (what == "threat") // hud2 threat [facts] | trace <frames> <file> | reset: the threat sphere's facts
        return ThreatCommand(in);
    if (what == "hit") // hud2 hit <x> <y>: the control the game's hit test finds at a pixel (the hotspot question)
    {
        float x = 0, y = 0;
        in >> x >> y;
        const uintptr_t c = ui::HitTest(x, y);
        char b[96];
        sprintf_s(b, "hit %.0f %.0f -> %s (%08X)", x, y, c ? ui::ControlName(c) : "-", static_cast<u32>(c));
        return b;
    }
    if (what == "hot" || what == "click") // the keyboard form's hotspots / a click's action (hud2_click.cpp)
        return HotCommand(what, in);
    if (what == "kitdump") // hud2 kitdump <passes> <file>: the draw kit's next passes as submitted (hud2_kit.h DumpPasses)
    {
        int passes = 0;
        std::string path;
        in >> passes;
        std::getline(in >> std::ws, path); // (the rest of the line: a path may hold spaces)
        return hud2kit::DumpPasses(path, path.empty() ? 0 : passes);
    }
    if (what == "bench") // hud2 bench passes [<n> <folder> [<name>]]: every kit pass of the next n frames (hud2_record.h Passes)
    {
        std::string sub;
        in >> sub;
        if (sub != "passes")
            return "usage: hud2 bench passes [<n> <folder> [<name>] | 0]";
        return hud2rec::Passes(in, std::string("live") + (g_m.kbm ? "_kbm" : "_pad"));
    }
    if (what == "fontdump") // hud2 fontdump <file>: every font atlas built so far (render.h FontDump)
    {
        std::string path;
        std::getline(in >> std::ws, path);
        return path.empty() ? std::string("hud2 fontdump <file>") : render::FontDump(path);
    }
    if (what == "list") // hud2 list [on|off|0..4]: the keyboard form's contact list mode and its filter
    {
        std::string v;
        in >> v;
        // (the one setter, hud2.h SetListFilter: "on" the filter last picked, "off" none picked)
        const int k = v == "off" ? h2::kFilterNone : v == "on" ? g_m.listFilter : v.empty() ? -1 : std::clamp(atoi(v.c_str()), 0, 4);
        const bool set = k >= 0 && SetListFilter(k);
        return "hud2 list=" + std::to_string(g_m.list) + " filter=" + std::to_string(g_m.listFilter) + (k >= 0 && !set ? " (refused: HUD 2 not active)" : "");
    }
    if (what == "tree") // hud2 tree <root label>: the native panel's controls (the wireframe question)
    {
        std::string label;
        in >> label;
        return hudvis::Tree(label);
    }
    if (what == "marks") // hud2 marks: the target's projection against the game's own record, probe T4
    {
        indicators::Mark rec[64];
        const int n = indicators::Read(rec, 64);
        std::ostringstream o;
        o << "marks records=" << n << " object=" << std::hex << indicators::Object() << std::dec << "\n";
        for (int i = 0; i < n; ++i)
        {
            if (rec[i].id == g_m.targetId)
                o << "target proj=(" << static_cast<int>(g_m.tMark.x) << "," << static_cast<int>(g_m.tMark.y) << ") rec=(" << static_cast<int>(rec[i].x) << ","
                  << static_cast<int>(rec[i].y) << ") r=" << g_m.tMark.r << " s=" << rec[i].s << " flags=" << std::hex << rec[i].flags << std::dec << "\n";
            o << "  id=" << rec[i].id << " on=" << rec[i].onScreen << " dist=" << rec[i].distance << "\n";
        }
        // the off-screen reads (Model tMark.ang, wMarks) as the last frame took them, the comm window and the chat input now
        o << "t_mark on=" << g_m.tMark.onScreen << " ang_ok=" << g_m.tMark.angOk << " ang=" << g_m.tMark.ang << "\n";
        for (int i = 0; i < 2; ++i)
        {
            const Model::WayMark& w = g_m.wMarks[i];
            indicators::Mark r;
            const bool read = indicators::ReadWaypoint(i, r);
            o << "w_mark " << i << " on=" << w.on << " id=" << w.id << " screen=" << w.onScreen << " xy=(" << static_cast<int>(w.x) << ","
              << static_cast<int>(w.y) << ") ang_ok=" << w.angOk << " ang=" << w.ang << " rec=" << read << " rec_on=" << (read && r.onScreen)
              << " rec_xy=(" << static_cast<int>(r.x) << "," << static_cast<int>(r.y) << ")\n";
        }
        std::wstring caption;
        float rect[4];
        hud2comm::ReadIn(caption, rect);
        o << "comm caption=\"" << text::Utf8(caption) << "\" rect=(" << rect[0] << "," << rect[1] << "," << rect[2] << "," << rect[3] << ")\n";
        mpchat::LineModel line;
        const bool typing = mpchat::ReadLine(line) && line.state.shown;
        o << "chat caret=" << (typing ? line.caret : -1) << " text=\"" << (typing ? text::Utf8(line.text) : std::string()) << "\"\n";
        return o.str();
    }
    if (what == "credits") // hud2 credits <n>: the ship panel's number, the long ones' test (-1: the player's again)
    {
        in >> g_creditsTest;
        return "credits " + std::to_string(g_creditsTest);
    }
    // hud2 notice [credits <balance> <rise> | item <units> <name ...> | full <units> <name ...> | clear]: TEST ONLY - feeds the
    // flight notice as a payout / a tractored item would ("full": a take that filled the ship to its limit, issue 87) (sims
    // and frames without a mission or loot); bare: what it holds and where it stands
    if (what == "notice")
    {
        std::string kind;
        in >> kind;
        hud2notice::Notice& n = g_m.notice;
        if (kind == "credits")
        {
            long long now = 0, rise = 0;
            in >> now >> rise;
            n.Credit(now, rise);
        }
        else if (kind == "item" || kind == "full")
        {
            int units = 0;
            std::string name;
            in >> units;
            std::getline(in, name);
            const size_t at = name.find_first_not_of(' ');
            n.Add(0, Upper(str::Widen(at == std::string::npos ? std::string() : name.substr(at))), units, kind == "full");
        }
        else if (kind == "clear")
            n.Clear();
        char b[200];
        snprintf(b, sizeof b, "notice up=%d alpha=%.2f left=%.1f credits=%d cash=%lld gain=%lld items=%d more=%d",
                 n.Up() ? 1 : 0, n.alpha, n.left, n.credits ? 1 : 0, n.cash, n.gain, n.nItems, n.nExtra);
        std::string s = b;
        for (int i = 0; i < n.nItems; ++i)
            s += " | " + str::Narrow(n.items[i].name) + " x" + std::to_string(n.items[i].count) + (n.items[i].full ? " FULL" : "");
        return s;
    }
    if (what == "alert") // hud2 alert shield|hull|missile|cargo|tractor <3-6>: that alert's card on the live HUD, for frames (3 s)
    {
        using A = presets::Action;
        std::string which;
        in >> which;
        if (which == "shield")
            Alert(L"SHIELD FAILING", kHostile, -1, h2::kAlertShield), AlertPrompt(A::Battery, L"BATTERY");
        else if (which == "hull")
            Alert(L"HULL CRITICAL", kHostile, 1, h2::kAlertHull), AlertPrompt(A::Nanobot, L"NANOBOTS");
        else if (which == "missile")
            Alert(L"MISSILE INCOMING", kHostile, 1, h2::kAlertMissile), AlertPrompt(A::Cm, L"COUNTERMEASURE");
        else if (which == "disrupted") // (the game's own card, hud2_data.cpp; the arch's run-down: hud2 core disrupt)
            Alert(L"CRUISE DISRUPTED", kAmber, 0, h2::kAlertDisrupted), AlertPrompt(A::Cruise, L"RECHARGE");
        else if (which == "cargo")
            Alert(L"CARGO HOLD FULL", kChrome, 0, h2::kAlertHoldFull), AlertNone(L"NO ROOM FOR LOOT");
        else if (which == "tractor")
        {
            int reason = 0;
            in >> reason;
            if (!AlertTractor(reason))
                return "no text for reason " + std::to_string(reason);
        }
        else
            return "hud2 alert shield|hull|missile|cargo|tractor <3-6>";
        return "alert " + which;
    }
    if (what == "simloot") // TEST ONLY: hud2 simloot <n> <dist> <name ...> | off (the `loot` sim with nothing targeted: issue 78)
    {
        std::string n, dist, w, name;
        in >> n >> dist;
        while (in >> w)
            name += (name.empty() ? "" : " ") + w;
        if (n.empty() || n == "off" || name.empty())
        {
            g_simLootN = 0;
            return "hud2 simloot off (usage: hud2 simloot <n> <dist> <name ...>)";
        }
        std::replace(dist.begin(), dist.end(), '_', ' '); // ("1.2_km": one word on the command line)
        g_simLootN = std::max(1, atoi(n.c_str())), g_simLootDist = str::Widen(dist), g_simLootName = str::Widen(name);
        return "hud2 simloot " + std::to_string(g_simLootN) + " '" + name + "' " + dist;
    }
    if (what == "simmark") // TEST ONLY: hud2 simmark <x0> <y0> [<x1> <y1> <sec>] | off (the sim target's place: issue 77)
    {
        std::string a;
        in >> a;
        if (a.empty() || a == "off")
        {
            g_simMark.on = false;
            return "hud2 simmark off";
        }
        SimMark s;
        s.on = true, s.x0 = s.x1 = static_cast<float>(atof(a.c_str()));
        in >> s.y0;
        s.y1 = s.y0;
        if (in >> s.x1 >> s.y1 >> s.sec)
            s.t0 = flclock::WallSec();
        else
            s.x1 = s.x0, s.y1 = s.y0, s.sec = 0;
        g_simMark = s;
        char b[120];
        snprintf(b, sizeof b, "hud2 simmark (%.3f, %.3f) -> (%.3f, %.3f) %.2f s each way", s.x0, s.y0, s.x1, s.y1, s.sec);
        return b;
    }
    if (what == "sim")
    {
        std::string s;
        in >> s;
        if (s == "list")
            return "hud2 sim " + hud2sim::Names() + " [+comm on any: the comm surface shows] | off (modules\\hud\\docs\\UI_HUD2_PRESETS.md 6 step 2)";
        // <name>[+comm]: an unknown name or modifier is refused (the sim stays as it was)
        const hud2sim::Parsed p = hud2sim::Parse(s);
        if (!p.ok)
            return "hud2 sim: unknown '" + s + "' (names: " + hud2sim::Names() + ", +comm; off)";
        g_sim = p.base, g_fs.simComm = p.comm;
        g_objSeq = 0xFFFFFFFF, g_m.place.clear(), g_m.placeLeft = 0, g_m.alertLeft = 0; // the live values again
        g_slow = 1;
        return "hud2 sim " + (g_sim.empty() ? std::string("off (live data)") : hud2sim::Label(g_sim, g_fs.simComm));
    }
    std::ostringstream o;
    const uiopt::UiOptions& u = uiopt::Get();
    o << "hud2 active=" << g_fs.active << " visible=" << g_fs.visible << " t=" << g_fs.t << " force=" << g_force
      << " sim=" << hud2sim::Label(g_sim, g_fs.simComm) << " switches=" << g_fs.switches << " state=" << StateName(g_m.state)
      << " kbm=" << g_m.kbm << " combat=" << g_combat << " cursor=" << (g_cursorHiddenNote ? "hidden" : "shown")
      << "\n";
    o << "settings style=" << u.hudStyle << " fade=" << u.hudFade << " opacity=" << u.hudOpacity
      << " numbers=" << u.hudNumbers << " threats=" << u.hudThreats << " context=" << u.hudContext
      << " prompts=" << u.hudPrompts << " alerts=" << u.hudAlerts << " info=" << u.hudInfo << " wireframes=" << u.hudWireframes
      << " transition=" << u.hudTransition << "\n";
    o << "ring hull=" << g_m.hull << " shield=" << g_m.shield << " power=" << g_m.power << " speed=" << g_m.speed
      << " cruise=" << g_m.cruise << " charge=" << g_m.charge << " missiles=" << g_m.missiles << " hitAge=" << g_m.hitAge
      << "\n";
    ai::DockPathRead dp; // (the game's dock path: the ETA's points, GitHub 96)
    if (ai::DockPath(dp))
        o << "dockpath state=" << dp.state << " flags=" << dp.flags << " dest=" << dp.dest[0] << "," << dp.dest[1]
          << "," << dp.dest[2] << " facing=" << dp.facing[0] << "," << dp.facing[1] << "," << dp.facing[2]
          << " intercept=" << dp.intercept[0] << "," << dp.intercept[1] << "," << dp.intercept[2]
          << " spline=" << (dp.spline ? 1 : 0) << " p1=" << dp.sp[1][0] << "," << dp.sp[1][1] << "," << dp.sp[1][2] << "\n";
    o << "nav objective='" << text::Utf8(g_m.objective) << "' man=" << g_m.man << " '" << text::Utf8(g_m.manName) << " "
      << text::Utf8(g_m.manDest) << "' progress=" << g_m.progress << " eta='" << text::Utf8(g_m.eta) << "' eta_s=" << g_etaSec << " eta_raw=" << g_etaRaw << " ap=" << g_m.ap
      << " '" << text::Utf8(g_m.apMode) << "' wait='" << text::Utf8(g_m.wait) << "' info='" << text::Utf8(g_m.info)
      << "' event='" << text::Utf8(g_m.event) << "' comm=" << g_m.comm << " cine=" << g_m.cine << " fight=" << g_m.fight
      << " place='" << text::Utf8(g_m.place) << "' protect=" << g_m.protect << " refs=";
    for (u32 r : g_objRefs)
        o << r << ",";
    o << "\n";
    o << "target=" << g_m.target << " '" << text::Utf8(g_m.tName) << "' " << text::Utf8(g_m.tAtt) << " class='"
      << text::Utf8(g_m.tClass) << "' faction='" << text::Utf8(g_m.tFaction) << "' level=" << g_m.tLevel << " dist="
      << text::Utf8(g_m.tDist) << " bars=" << g_m.tBars << " shield=" << g_m.tShield << " hull=" << g_m.tHull
      << " threats=" << g_m.nThreats << " list=" << g_m.list << " filter=" << text::Utf8(g_m.filter) << " total="
      << g_m.listTotal << " first=" << g_m.listFirst << "\n";
    o << "alerts radiation=" << g_m.radiation << " tail=" << g_m.tail << " lag=" << g_m.lag << " form=" << hudvis::TargetFormOn() << "\n";
    o << "ship name='" << text::Utf8(g_m.shipName) << "' class='" << text::Utf8(g_m.shipClass) << "' realGroups="
      << g_m.realGroups << " ungrouped='" << text::Utf8(g_m.ungrouped) << "' manRun=" << g_m.manRun << "\n";
    o << "ship escorts=" << g_m.nEscorts << " hold=" << g_m.holdUsed << "/" << g_m.holdCap << " credits=" << g_m.credits
      << " | loadout nano=" << g_m.nano << " batt=" << g_m.batt << " cm=" << g_m.cm << " mines=" << g_m.mines
      << " groups=" << g_m.nGroups << " active=" << g_m.activeGroup + 1 << " '" << text::Utf8(g_m.groups[0])
      << "' launcher='" << text::Utf8(g_m.launcher) << "' ammo=" << g_m.ammo << " torpedo='" << text::Utf8(g_m.torpedo)
      << "' torpedoAmmo=" << g_m.torpedoAmmo << " locked=" << g_m.locked << " lock=" << hudinfo::MissileLock() << " tBars=" << g_m.tBars << "\n";
    o << "context:";
    for (int i = 0; i < g_m.nCtx; ++i)
        o << " [" << (g_m.ctx[i].key.empty() ? glyphs::Name(g_m.ctx[i].btn) : text::Utf8(g_m.ctx[i].key))
          << (g_m.ctx[i].hold ? "(hold)" : "") << "] " << text::Utf8(g_m.ctx[i].label);
    o << " | alert='" << text::Utf8(g_m.alert) << "' left=" << g_m.alertLeft << " loot=" << g_m.loot << " lootNearest='"
      << text::Utf8(g_m.lootName) << "' " << text::Utf8(g_m.lootDist) << " enemies=" << g_m.enemies << " prompts=";
    for (int i = 0; i < g_m.nCtx; ++i)
        o << (i ? " | " : "") << (g_m.ctx[i].btn != glyphs::COUNT ? glyphs::Name(g_m.ctx[i].btn) : "")
          << text::Utf8(g_m.ctx[i].key) << " "
          << text::Utf8(g_m.ctx[i].label);
    o << "\n";
    o << "lane entry=" << g_laneKey[0] << " exit=" << g_laneKey[1] << " final=" << g_laneFinal << " rings="
      << g_laneRings.size() << "\n";
    o << "wake shown=" << g_fs.wakeShown << " (1 ring 2 ship 4 loadout 8 target 16 nav) aim_ring=" << RingRadius() << " list_page=" << ListPage(g_m) << "\n";
    o << "perf update=" << g_perf.update << "ms render=" << g_perf.render << "ms (smoothed) drawn=" << g_perf.drawn
      << " | " << hud2kit::Status() << " | " << flicons::Status() << "\n";
    o << hudvis::Status();
    return o.str();
}
} // namespace hud2
