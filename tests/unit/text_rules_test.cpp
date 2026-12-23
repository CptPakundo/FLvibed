// core\game\screens\text_rules.h (pure): text entry's press rule (a text edit must hold the keyboard focus) and what the game's
// character handler 0x57CEB0 does with a character, in its order (audit 176_ U7).
#include "test.h"

#include "../../core/game/screens/text_rules.h"

#include <cstring>

using namespace textrules;

void Test_text_rules()
{
    // the press rule: no focus, a focus that is not a text edit, a text edit
    State s;
    CHECK(ActionMay(s, kChar) == kNoFocus);
    CHECK(ActionMay(s, kBackspace) == kNoFocus);
    CHECK(ActionMay(s, kEnter) == kNoFocus);
    s.focus = true;
    CHECK(ActionMay(s, kChar) == kNotText); // a window's own key handler (NN_Pause's +0x32C) holds it
    CHECK(ActionMay(s, kEnter) == kNotText);
    s.textEdit = true;
    CHECK(ActionMay(s, kChar) == kMay);
    CHECK(ActionMay(s, kBackspace) == kMay);
    CHECK(ActionMay(s, kEnter) == kMay);
    CHECK(ActionMay(s, 0) == kNoAction);
    CHECK(ActionMay(s, 4) == kNoAction);

    // the press rule does not ask the edit's limits: a full edit still gets the key (the game refuses it, or a plugin acts)
    s.maxChars = 30, s.chars = 30;
    CHECK(ActionMay(s, kChar) == kMay);

    // the character handler, in its order: not shown first, then a control character, then the limit
    State e;
    e.focus = e.textEdit = true;
    CHECK(CharEffectOf(e, false) == CharEffect::NotTaken);
    CHECK(CharEffectOf(e, true) == CharEffect::NotTaken);
    e.shown = true;
    CHECK(CharEffectOf(e, true) == CharEffect::Control);
    CHECK(CharEffectOf(e, false) == CharEffect::Inserted); // no limit (+0x510 = 0)
    e.maxChars = 30, e.chars = 29;
    CHECK(CharEffectOf(e, false) == CharEffect::Inserted);
    e.chars = 30;
    CHECK(CharEffectOf(e, false) == CharEffect::Full);
    CHECK(CharEffectOf(e, true) == CharEffect::Control); // a control character is taken before the limit is asked
    e.selection = true;
    CHECK(CharEffectOf(e, false) == CharEffect::Inserted); // a selection is replaced: the limit is not asked
    e.selection = false, e.maxChars = 0, e.chars = 500;
    CHECK(CharEffectOf(e, false) == CharEffect::Inserted);

    // a password's and an account's letters are not read
    CHECK(Secret("PromptEdit") && Secret("AccountID"));
    CHECK(!Secret("PromptEdit2") && !Secret("Prompt") && !Secret("LoadSave_Edit2") && !Secret("") && !Secret(nullptr));

    // the names the verbs print
    CHECK(!strcmp(ActionName(kChar), "char") && !strcmp(ActionName(kBackspace), "backspace") && !strcmp(ActionName(kEnter), "enter"));
    CHECK(!strcmp(RefusalName(kMay), "may"));
    CHECK(!strcmp(CharEffectName(CharEffect::Full), "full"));
}
