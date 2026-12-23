// core\game\screens\prefs_rules.h and keymap_rules.h (pure): the game's Options screen's questions in the handler's order, the
// press rule (the window's own button, shown), what PrefsMessage 0x4AC0A0 does with a click that landed, and the CONTROLS page's
// binder rules (0x4AFB80, 0x4AD600, the refused keys at 0x611E28) (audit 176_ U4).
#include "test.h"

#include "../../core/game/screens/keymap_rules.h"
#include "../../core/game/screens/prefs_rules.h"

#include <cstring>
#include <initializer_list>

using namespace prefsrules;

static State Open(int page)
{
    State s;
    s.page = s.target = page;
    for (bool& t : s.tab)
        t = true;
    s.tab[kCredits] = false; // (in game: no CREDITS button)
    s.close = s.defaults = s.cancel = true;
    return s;
}

void Test_prefs_rules()
{
    // the questions: the resolution's first (+0x84A stands with it, seen 19 Dec 2026), then the leave, then the capture
    CHECK(QuestionOf(false, false, false) == Question::None);
    CHECK(QuestionOf(true, true, false) == Question::KeepResolution);
    CHECK(QuestionOf(true, false, true) == Question::Leave);
    CHECK(QuestionOf(false, true, true) == Question::KeepResolution);
    CHECK(QuestionOf(false, false, true) == Question::KeyCapture);
    CHECK(!strcmp(QuestionName(Question::KeepResolution), "keep resolution"));
    {
        SizeTry z; // 1280x800 is not in HD Edition's list: the tried size stays after NO, and the size before is known to hand back
        z.Step(Question::None, 1280, 800, 0);
        z.Step(Question::KeepResolution, 1024, 768, 10);
        CHECK(z.standing && !z.over && !z.Moved());
        z.Step(Question::None, 1024, 768, 7);
        CHECK(z.over && z.Moved() && z.beforeW == 1280 && z.beforeH == 800);
        z.Step(Question::None, 1280, 800, 7);
        CHECK(!z.Moved());
        const auto owed = [](double left, double end, int answer) // (the tried size goes back after our NO or the countdown alone; `end` under -90: the window goes too)
        {
            SizeTry t;
            t.Step(Question::None, 1280, 800, 0), t.Step(Question::KeepResolution, 1024, 768, left);
            if (answer)
                t.Answered(answer > 0);
            if (end < -90)
                t.Gone(1024, 768);
            else
                t.Step(Question::None, 1024, 768, end);
            return t.Owed();
        };
        CHECK(owed(7, 7, -1) && owed(0.02, -0.01, 0) && owed(3, -0.4, 0) && owed(3, 10, 0) && !owed(7, 7, 1) && !owed(0.02, 0.02, 1) && !owed(7, 7, 0));
        CHECK(owed(7, -99, 0) && owed(7, -99, -1) && !owed(7, -99, 1));
    }

    // the press rule: the window's own button, built and shown
    State s = Open(kGeneral);
    CHECK(ActionMay(s, kTab, kAudio) == kMay);
    CHECK(ActionMay(s, kTab, kCredits) == kNoButton);
    CHECK(ActionMay(s, kTab, 5) == kBadArg && ActionMay(s, kTab, -1) == kBadArg);
    CHECK(ActionMay(s, kClose, 0) == kMay && ActionMay(s, kDefaults, 0) == kMay && ActionMay(s, kCancel, 0) == kMay);
    CHECK(ActionMay(s, kYes, 0) == kNoButton && ActionMay(s, kNo, 0) == kNoButton); // (no question: its buttons hidden)
    CHECK(ActionMay(s, kSubTab, 0) == kNoButton && ActionMay(s, kSubTab, 3) == kBadArg);
    CHECK(ActionMay(s, kRowKey, 26) == kBadArg && ActionMay(s, kRowKey, 0) == kNoButton);
    CHECK(ActionMay(s, 99, 0) == kNoAction);
    s.close = false;
    CHECK(ActionMay(s, kClose, 0) == kNoButton);

    // what the handler does with a landed click
    s = Open(kGeneral);
    CHECK(EffectOf(s, kClose) == kActs && EffectOf(s, kCancel) == kActs);
    CHECK(TabEffect(s, kGeneral) == kIgnoredCurrent && TabEffect(s, kAudio) == kActs);
    CHECK(EffectOf(s, kSubTab) == kIgnoredOtherPage && EffectOf(s, kRowKey) == kIgnoredOtherPage);
    CHECK(EffectOf(s, kYes) == kIgnoredNoQuestion);
    s.question = Question::KeepResolution;
    CHECK(EffectOf(s, kYes) == kActs && EffectOf(s, kNo) == kActs);
    CHECK(EffectOf(s, kClose) == kIgnoredQuestion && TabEffect(s, kAudio) == kIgnoredQuestion);
    s.turning = true; // (+0x8A0 is tested before every question)
    CHECK(EffectOf(s, kYes) == kIgnoredTurning && TabEffect(s, kAudio) == kIgnoredTurning);
    s = Open(kControls);
    CHECK(EffectOf(s, kSubTab) == kActs && EffectOf(s, kRowKey) == kActs);
    s.page = kLeaving;
    CHECK(EffectOf(s, kClose) == kIgnoredLeaving && TabEffect(s, kAudio) == kIgnoredCurrent);

    // PerfOptions.ini on a page change and on leaving, not per value
    CHECK(WritesPerfOptions(kGeneral, kAudio) && WritesPerfOptions(kAudio, kLeaving) && !WritesPerfOptions(kAudio, kAudio));
    CHECK(!strcmp(ActionName(kRowKey), "key") && !strcmp(PageName(kPerformance), "performance") && !strcmp(PageName(9), "?"));
    CHECK(!strcmp(EffectName(kIgnoredQuestion), "ignored: a question stands"));

    // the binder: the refused keys keep the capture waiting
    using namespace keymaprules;
    for (int k : {0x10, 0x11, 0x12, 0x1B, 0x70, -1, 0x5B, 0x5C})
        CHECK(BinderRefuses(k) && OnKey(k, false) == KeyResult::Refused);
    CHECK(!BinderRefuses('W') && !BinderRefuses(-2) && !BinderRefuses(0x71));
    CHECK(OnKey('W', false) == KeyResult::Bound && OnKey('W', true) == KeyResult::Conflict);
    // the capture opens on a command with a kind that is editable; CLEAR by the kind
    CHECK(CaptureOpens(1, true) && !CaptureOpens(0, true) && !CaptureOpens(1, false));
    CHECK(ClearOffered(1, false) && !ClearOffered(3, false) && ClearOffered(2, false));
    CHECK(ClearOffered(2, true) && !ClearOffered(1, true) && !ClearOffered(3, true));
}
