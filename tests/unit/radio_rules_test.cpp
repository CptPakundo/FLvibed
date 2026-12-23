// Lane radio's pure rules: core\ui\talk.h Takes (S10: one speaker, the more important first), modules\subtitles\src\impl\edition.h
// Classify (english_over_dubbed: only a known dubbed edition turns the subtitles off) and bars.h Next (cutscene_bars: the
// cinematic aspect set to the screen's and handed back to its owner).
#include "test.h"

#include "../../core/ui/talk.h"
#include "../../modules/subtitles/src/impl/bars.h"
#include "../../modules/subtitles/src/impl/edition.h"

void Test_radio_rules()
{
    // ---- talk::Takes: a line takes the one place from the same class or a less important one, never from a more important one
    CHECK(talk::Takes(talk::kStory, talk::kStory));       // the newer of a class wins
    CHECK(talk::Takes(talk::kStory, talk::kDirected));    // a story line displaces a dock reply
    CHECK(!talk::Takes(talk::kDirected, talk::kStory));   // a dock reply gives way to a story line
    CHECK(talk::Takes(talk::kDirected, talk::kDirected));
    CHECK(!talk::Takes(talk::kChatter, talk::kDirected)); // chatter never displaces dialogue
    {
        // Post keeps the same rule: the story line stays in the top slot, the directed line goes to the side chat
        static double now = 0;
        const auto clock = [] { return now; };
        talk::Box b(clock);
        talk::Line story, dock;
        story.cls = talk::kStory, story.name = L"King", story.live = 5;
        dock.cls = talk::kDirected, dock.name = L"Fort Bush", dock.live = 5;
        talk::Post(b, story);
        now = 0.5, talk::Post(b, dock);
        CHECK(b.hasTop && b.top.name == L"King");
        CHECK(b.side.size() == 1 && b.side[0].name == L"Fort Bush");
        talk::Box c(clock);
        now = 0;
        talk::Post(c, dock);
        now = 0.5, talk::Post(c, story);
        CHECK(c.top.name == L"King" && c.side.size() == 1 && c.side[0].name == L"Fort Bush");
    }

    // ---- edition::Classify: only a positive match with a dubbed edition is dubbed
    CHECK(!edition::Classify("9fb0c85a1f88e516762d71cbfbb69fa7").dubbed); // English (official)
    CHECK(strcmp(edition::Classify("9fb0c85a1f88e516762d71cbfbb69fa7").language, "English (official)") == 0);
    CHECK(edition::Classify("403c420f051dc3ce14fcd2f7b63cf0c8").dubbed); // German (official)
    CHECK(edition::Classify("78a283161a7aa6c91756733a4b456ab1").dubbed); // French (official)
    CHECK(edition::Classify("1c5736b9c808538ff77174c29a2ffa08").dubbed); // Russian (Noviy Disk)
    CHECK(!edition::Classify("17933dcced8a8faa0c1f2316f8289c35").dubbed); // Spanish text translation: voices not known dubbed
    CHECK(!edition::Classify("d903d46539f906a129aed57e15b17f7c").dubbed); // unknown (a modified file): shown
    CHECK(strcmp(edition::Classify("").language, "unknown") == 0 && !edition::Classify("").dubbed); // not read: shown
    CHECK(!edition::Classify("403C420F051DC3CE14FCD2F7B63CF0C8").dubbed); // (the read gives lower case; other case: unknown)

    // ---- bars::Next
    {
        bars::State s;
        float v = 0;
        // bars on, nothing written: K stays the owner's
        CHECK(bars::Next(s, true, 2.4711f, 1.7778f, 0.0, v) == bars::kNone && v == 2.4711f);
        // off: K = A, the owner's value kept
        CHECK(bars::Next(s, false, 2.4711f, 1.7778f, 0.1, v) == bars::kWrite && v == 1.7778f && s.theirs == 2.4711f);
        CHECK(bars::Next(s, false, 1.7778f, 1.7778f, 0.2, v) == bars::kNone); // held: nothing more
        // a resolution change with no other writer: the new A
        CHECK(bars::Next(s, false, 1.7778f, 1.6f, 0.3, v) == bars::kWrite && v == 1.6f && s.theirs == 2.4711f);
        // on again: handed back (the owner refits it; else the value found before)
        CHECK(bars::Next(s, true, 1.6f, 1.6f, 0.4, v) == bars::kGiveBack && v == 2.4711f && !s.wrote);
        CHECK(bars::Next(s, true, 2.4711f, 1.6f, 0.5, v) == bars::kNone);
    }
    {
        // JFLP writes its own value at a resolution change: that is the owner's value now
        bars::State s;
        float v = 0;
        bars::Next(s, false, 2.4711f, 1.7778f, 0.0, v);
        CHECK(bars::Next(s, false, 2.224f, 1.6f, 1.0, v) == bars::kWrite && v == 1.6f && s.theirs == 2.224f);
        CHECK(bars::Next(s, true, 1.6f, 1.6f, 2.0, v) == bars::kGiveBack && v == 2.224f);
    }
    {
        // the screen already at K (FLUF's widescreen): nothing to write
        bars::State s;
        float v = 0;
        CHECK(bars::Next(s, false, 1.7778f, 1.7778f, 0.0, v) == bars::kNone && !s.wrote);
    }
    {
        // a writer fighting every frame: left to it after three changes within 10 s
        bars::State s;
        float v = 0;
        bars::Next(s, false, 2.0f, 1.5f, 0.0, v);
        bars::Next(s, false, 2.0f, 1.5f, 0.1, v);
        bars::Next(s, false, 2.0f, 1.5f, 0.2, v);
        CHECK(bars::Next(s, false, 2.0f, 1.5f, 0.3, v) == bars::kNone && s.yielded);
        CHECK(bars::Next(s, true, 2.0f, 1.5f, 0.4, v) == bars::kNone && !s.yielded); // on again: the next off tries anew
    }
}
