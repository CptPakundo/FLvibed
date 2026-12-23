// The game's question boxes, read and answered: dialog_screen.h.
#include "dialog_screen.h"
#include "nnhelp_screen.h"
#include "question_rules.h"
#include "text_screen.h"

#include "flexe.h"
#include "game/room.h"
#include "game/session.h"
#include "ui/winplates.h"

#include <algorithm>

namespace dialogscreen
{
using namespace winplates;

// what each class calls its controls (docs\game\multiplayer.md "Dialogs", docs\game\menus.md; the mission box's button words seen in
// a bench world 19 Dec 2026)
struct Names
{
    const int* fam;
    const char *title, *text, *edit;
    const char* answers[4][2]; // a button, the control of its words (null: it has none)
};
static const Names kNames[] = {
    {&kFamConfirm, nullptr, "Confirm_delTxt", nullptr, {{"Confirm_delBtnYes", "Confirm_delBtnYesText"}, {"Confirm_delBtnNo", "Confirm_delBtnNoText"}}},
    {&kFamExit, nullptr, "ExitText", nullptr, {{"ExitButtonBox0", "ExitButtonText0"}, {"ExitButtonBox1", "ExitButtonText1"}}},
    {&kFamError, "ErrorDialogTitle", "Text", nullptr, {{"ErrorOkayButton", "ErrorOkayText"}}},
    {&kFamNetOp, nullptr, "ExitText", nullptr, {}},
    {&kFamPrompt, nullptr, "PromptText", "PromptEdit",
     {{"PromptYes", "PromptYesText"}, {"PromptNo", "PromptNoText"}, {"PromptOk", "PromptOkText"}, {"PromptExit", nullptr}}},
    {&kFamPopup, "MissionMessageTitle", "MissionMessageText", nullptr,
     {{"MMOkButton", "MMOkText"}, {"MMYesButton", "MMYesText"}, {"MMNoButton", "MMNoText"}, {"MMLaterButton", "MMLaterText"}}},
    // (the bar's; its X, OfferDialogCloseButton, says what DECLINE or CLOSE says: no answer of its own)
    {&kFamOffer, "OfferDialogTitle", "OfferDialogOfferText", nullptr,
     {{"OfferDialogAcceptButton", "OfferDialogAcceptText"}, {"OfferDialogDeclineButton", "OfferDialogDeclineText"}, {"OfferDialogClose2Button", "OfferDialogCloseText"}}},
};

bool IsDialog(int fam)
{
    return fam != kFamPopup && std::any_of(std::begin(kNames), std::end(kNames), [&](const Names& n) { return *n.fam == fam; });
}

static u32 ShownChild(u32 root, const char* name)
{
    const u32 c = name ? Child(root, name) : 0;
    return c && Shown(c) ? c : 0;
}
// A control's words: a plain text's one string, a rich text's paragraphs by the control's own parse.
static bool Words(u32 ctl, std::vector<std::wstring>& out)
{
    out.clear();
    std::wstring s;
    if (TextOf(ctl, s))
    {
        for (size_t at = 0; at <= s.size();)
        {
            const size_t end = std::min(s.size(), s.find(L'\n', at));
            out.push_back(s.substr(at, end - at)), at = end + 1;
        }
        return true;
    }
    std::vector<inforules::Para> paras;
    if (!ctl || !infobody::ReadText(ctl, paras))
        return false;
    for (const inforules::Para& p : paras)
        out.push_back(p.Text());
    return true;
}
static std::wstring Line(u32 ctl)
{
    std::vector<std::wstring> all;
    std::wstring s;
    if (Words(ctl, all))
        for (const std::wstring& p : all)
            s += s.empty() || p.empty() ? p : L" " + p;
    return s;
}

bool Read(Box& b, u32 root)
{
    b = Box();
    u32 vt = 0;
    if (!root || !R32(root, vt))
        return false;
    for (const Names& n : kNames)
    {
        if (!kFamilies[*n.fam].vt->is(vt))
            continue;
        b.fam = *n.fam;
        if (n.title)
            b.title = Line(Child(root, n.title));
        if (!Words(Child(root, n.text), b.paras))
            return false;
        if (const u32 edit = ShownChild(root, n.edit); edit)
        {
            textscreen::Model m;
            if (!textscreen::ReadEdit(edit, m))
                return false;
            b.edit = true, b.typed = m.state.chars;
        }
        for (const auto& a : n.answers)
            if (a[0] && ShownChild(root, a[0]))
            {
                b.answers.push_back({a[0], a[1] ? Line(Child(root, a[1])) : std::wstring()});
                if (a[1] && b.answers.back().word.empty())
                    return false;
            }
        return true;
    }
    return false;
}

// The window of the class `vt` a control stands in, itself its nearest: a confirm is a child of the pause menu's window
static u32 WindowOf(u32 ctl, hk::Sym& cls)
{
    u32 vt = 0;
    for (int i = 0; ctl && i < 8; ++i)
    {
        if (!R32(ctl, vt) || cls.is(vt))
            return cls.is(vt) ? ctl : 0;
        if (!R32(ctl + 4, ctl))
            return 0;
    }
    return 0;
}

u32 Standing(Box& b, int& row)
{
    // (the error's first: it lies over whatever failed)
    for (const int* fam : {&kFamError, &kFamConfirm, &kFamExit, &kFamPrompt})
        for (const Names& n : kNames)
            for (const auto& a : n.answers)
            {
                const u32 c = n.fam == fam && a[0] ? uiclick::FindVisible(a[0]) : 0;
                const u32 root = c ? WindowOf(c, *kFamilies[*fam].vt) : 0;
                if (!root || !Read(b, root) || b.edit || b.answers.empty())
                    continue;
                row = questionrules::BoxOf(kFamilies[*fam].label, b.paras.empty() ? std::wstring() : b.paras[0], false, session::MainMenuVisible());
                return row >= 0 ? root : 0;
            }
    return 0;
}

u32 AnswerCtl(u32 root, const char* button) { return ShownChild(root, button); }

bool Press(u32 root, const char* button)
{
    const u32 c = ShownChild(root, button);
    return c && uiclick::Click(c);
}} // namespace dialogscreen
