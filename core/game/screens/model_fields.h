// FLvibed - the field lists of the screens' models that HUD 2's page views draw (audit 296_ RF1; 267_ rule R2: a model is data
// that can be written down): one `Fields(v, x)` per struct, each in its struct's namespace, calling v("name", member) for
// every member in order. A visitor is the design bench's scene writer and reader (modules\hud\src\hud2_state_io.h Writer /
// Reader, found by the argument's namespace) or a unit test's filler and coverage check (tests\unit\page_scene_test.cpp); a pin
// per struct at the end (core\fields.h) fails the build when the struct changes and its list does not. Plain values only:
// a model holds no pointer (the three it held are values since RF1). The chat window's model (mpchat::WindowModel: its
// `why` texts are pointers) is not listed yet: no scene of its is recorded (296_).
#pragma once
#include "fields.h"
#include "board_model.h"
#include "inventory_model.h"
#include "market_model.h"
#include "mlog_model.h"
#include "nnhelp_model.h"
#include "prices_model.h"
#include "repair_model.h"
#include "shiptrade_model.h"
#include "status_model.h"

namespace screens
{
template <class V> void Fields(V& v, List& x) { v("count", x.count), v("sel", x.sel), v("first", x.first), v("rows", x.rows); }
template <class V> void Fields(V& v, CompareRow& x) { v("label", x.label), v("value", x.value), v("delta", x.delta), v("delta_rgb", x.deltaRgb); }
template <class V> void Fields(V& v, CompareBlock& x)
{
    v("ok", x.ok), v("head", x.head), v("slot", x.slot), v("head_rgb", x.headRgb), v("versus", x.versus), v("rows", x.rows);
}
template <class V> void Fields(V& v, Place& x) { v("name", x.name), v("what", x.what), v("distance", x.distance), v("attitude", x.attitude); }
template <class V> void Fields(V& v, Here& x) { v("docked", x.docked), v("system", x.system), v("place", x.place); }
template <class V> void Fields(V& v, Quote& x)
{
    v("price", x.price), v("buy_here", x.buyHere), v("sells", x.sells), v("base", x.base), v("system", x.system);
}
} // namespace screens

namespace equiprules
{
template <class V> void Fields(V& v, Hp& x) { v("name", x.name), v("types", x.types); }
} // namespace equiprules

namespace finalrules
{
template <class V> void Fields(V& v, Deal& x)
{
    v("read", x.read), v("partner", x.partner), v("ship", x.ship), v("gate", x.gate), v("price", x.price), v("trade_in", x.tradeIn);
    v("dealer_side", x.dealerSide), v("player_side", x.playerSide), v("cash", x.cash);
}
} // namespace finalrules

namespace inforules
{
template <class V> void Fields(V& v, Run& x) { v("text", x.text), v("attrs", x.attrs), v("heading", x.heading); }
template <class V> void Fields(V& v, Para& x) { v("runs", x.runs); }
} // namespace inforules

namespace infobody
{
template <class V> void Fields(V& v, Body& x) { v("kase", x.kase), v("target", x.target), v("title", x.title), v("paras", x.paras); }
template <class V> void Fields(V& v, Model& x) { v("body", x.body), v("fresh", x.fresh); }
} // namespace infobody

namespace mlogscreen
{
template <class V> void Fields(V& v, Model& x)
{
    v("objective", x.objective), v("places", x.places), v("places_due", x.placesDue), v("mission", x.mission), v("timer", x.timer);
    v("here", x.here), v("ship", x.ship), v("journal", x.journal);
}
template <class V> void Fields(V& v, DeathButton& x)
{
    v("ok", x.ok), v("x0", x.x0), v("y0", x.y0), v("x1", x.x1), v("y1", x.y1), v("word", x.word);
}
template <class V> void Fields(V& v, DeathModel& x) { v("buttons", x.buttons), v("mouse_x", x.mouseX), v("mouse_y", x.mouseY); }
} // namespace mlogscreen

namespace boardscreen
{
template <class V> void Fields(V& v, Row& x)
{
    v("box", x.box), v("type", x.type), v("reward", x.reward), v("dest", x.dest), v("title", x.title), v("difficulty", x.difficulty);
    v("headline", x.headline);
}
template <class V> void Fields(V& v, Model& x)
{
    v("mode", x.mode), v("side", x.side), v("picked", x.picked), v("text_acc", x.textAcc), v("sel", x.sel), v("rows", x.rows);
    v("job_total", x.jobTotal), v("job_first", x.jobFirst), v("job_rows", x.jobRows), v("reward", x.reward), v("dest", x.dest);
    v("title", x.title), v("rejected", x.rejected), v("headline", x.headline), v("ticker_text", x.tickerText), v("ticker", x.ticker);
    v("bar", x.bar), v("bar_pos", x.barPos), v("bar_lo", x.barLo), v("bar_hi", x.barHi), v("text_side", x.textSide), v("accept", x.accept);
}
} // namespace boardscreen

namespace inventoryscreen
{
template <class V> void Fields(V& v, Item& x)
{
    v("desc", x.desc), v("arch", x.arch), v("row", x.row), v("count", x.count), v("id", x.id), v("mounted", x.mounted);
    v("health", x.health), v("name", x.name), v("hp", x.hp);
}
template <class V> void Fields(V& v, Loadout& x) { v("guns", x.guns), v("hull", x.hull), v("shield", x.shield), v("energy", x.energy); }
template <class V> void Fields(V& v, Shown& x)
{
    v("items", x.items), v("free", x.free), v("list", x.list), v("load", x.load), v("filter_word", x.filterWord);
    v("jettison_armed", x.jettisonArmed), v("ship_view", x.shipView), v("ship_rect", x.shipRect), v("cells", x.cells);
    v("n_cells", x.nCells);
}
template <class V> void Fields(V& v, ShipFacts& x)
{
    v("ok", x.ok), v("hull", x.hull), v("hold", x.hold), v("nanobots", x.nanobots), v("batteries", x.batteries), v("guns", x.guns);
    v("turrets", x.turrets), v("gun_class", x.gunClass), v("shield_class", x.shieldClass);
}
template <class V> void Fields(V& v, Model& x)
{
    v("shown", x.shown), v("root", x.root), v("pad", x.pad), v("visible", x.visible), v("jettison", x.jettison), v("qty", x.qty);
    v("most", x.most), v("filter", x.filter), v("empty", x.empty), v("fits", x.fits), v("can_mount", x.canMount);
    v("jet_button", x.jetButton), v("trade", x.trade), v("can_tag", x.canTag), v("tagged", x.tagged), v("tagged_arch", x.taggedArch);
    v("gun_line", x.gunLine), v("ship", x.ship), v("in_space", x.inSpace), v("ship_view_ok", x.shipViewOk), v("facts", x.facts);
    v("compare", x.compare), v("block", x.block), v("credits", x.credits), v("cargo", x.cargo), v("used", x.used), v("cap", x.cap);
}
} // namespace inventoryscreen

namespace marketscreen
{
template <class V> void Fields(V& v, Row& x)
{
    v("arch", x.arch), v("desc", x.desc), v("row", x.row), v("count", x.count), v("hp", x.hp), v("id", x.id), v("mounted", x.mounted);
    v("health", x.health), v("deal", x.deal), v("name", x.name), v("slot", x.slot), v("no_slot", x.noSlot), v("price", x.price);
    v("price_read", x.priceRead), v("price_fresh", x.priceFresh), v("need", x.need), v("for_mounted", x.forMounted);
}
template <class V> void Fields(V& v, Model& x)
{
    v("mode", x.mode), v("dealer", x.dealer), v("inv", x.inv), v("rows", x.rows), v("list", x.list), v("side", x.side);
    v("buy_stop", x.buyStop), v("free", x.free), v("card_key", x.cardKey), v("card_text", x.cardText), v("card_first", x.cardFirst);
    v("card_lines", x.cardLines), v("card_room", x.cardRoom), v("card_step", x.cardStep), v("wheel_side", x.wheelSide);
    v("rows_due", x.rowsDue), v("trade_due", x.tradeDue), v("was_busy", x.wasBusy), v("price_first", x.priceFirst);
    v("filter_word", x.filterWord), v("filter_now", x.filterNow), v("cargo_read", x.cargoRead), v("used", x.used), v("cap", x.cap);
    v("guns", x.guns), v("hull", x.hull), v("shield", x.shield), v("energy", x.energy), v("tagged", x.tagged), v("selected", x.selected);
    v("can_trade", x.canTrade), v("slider", x.slider), v("price_text", x.priceText), v("total_text", x.totalText), v("qty", x.qty);
    v("most", x.most), v("error_help", x.errorHelp), v("need", x.need), v("yours", x.yours), v("can_tag", x.canTag), v("tag_on", x.tagOn);
    v("transfer_mesh", x.transferMesh), v("compare", x.compare), v("block", x.block), v("volume", x.volume);
    v("base_price", x.basePrice), v("fits", x.fits), v("ship_net", x.shipNet), v("trade_in", x.tradeIn);
    v("can_buy_final", x.canBuyFinal), v("back", x.back), v("routes", x.routes), v("why", x.why), v("deal", x.deal);
}
} // namespace marketscreen

namespace pricesscreen
{
template <class V> void Fields(V& v, Model& x)
{
    v("quotes", x.quotes), v("title", x.title), v("col_base", x.colBase), v("col_system", x.colSystem), v("col_buy_sell", x.colBuySell);
    v("col_price", x.colPrice), v("here", x.here), v("docked", x.docked), v("cargo", x.cargo), v("used", x.used), v("cap", x.cap);
    v("list", x.list), v("rows_due", x.rowsDue);
}
} // namespace pricesscreen

namespace repairscreen
{
template <class V> void Fields(V& v, Row& x)
{
    v("slot", x.slot), v("ticked", x.ticked), v("hull", x.hull), v("health", x.health), v("arch", x.arch), v("price", x.price);
    v("name", x.name);
}
template <class V> void Fields(V& v, Model& x)
{
    v("rows", x.rows), v("sel", x.sel), v("total", x.total), v("credits", x.credits), v("can_mend", x.canMend), v("ship_name", x.shipName);
    v("ship_ok", x.shipOk), v("ship_hull", x.shipHull), v("compare", x.compare), v("card_key", x.cardKey), v("card_text", x.cardText);
    v("card_first", x.cardFirst), v("card_lines", x.cardLines), v("card_room", x.cardRoom), v("rows_due", x.rowsDue);
}
} // namespace repairscreen

namespace shiptradescreen
{
template <class V> void Fields(V& v, Offer& x)
{
    v("price", x.price), v("refusal", x.refusal), v("level", x.level), v("name", x.name), v("kind", x.kind);
}
template <class V> void Fields(V& v, Stat& x) { v("label", x.label), v("mine", x.mine), v("diff", x.diff), v("verdict", x.verdict); }
template <class V> void Fields(V& v, Model& x)
{
    v("offers", x.offers), v("sel", x.sel), v("focus", x.focus), v("rs_was", x.rsWas), v("rs_repeat", x.rsRepeat), v("rows_due", x.rowsDue);
    v("card_arch", x.cardArch), v("card_text", x.cardText), v("card_first", x.cardFirst), v("card_lines", x.cardLines);
    v("card_room", x.cardRoom), v("device_pad", x.devicePad), v("credits", x.credits), v("budget", x.budget), v("hull", x.hull), v("own", x.own);
    v("can_buy", x.canBuy), v("need", x.need), v("compare", x.compare), v("stats", x.stats), v("n_stats", x.nStats);
}
} // namespace shiptradescreen

namespace statusscreen
{
template <class V> void Fields(V& v, Rep& x) { v("id", x.id), v("index", x.index), v("v", x.v), v("name", x.name); }
template <class V> void Fields(V& v, Focus& x) { v("filter", x.filter), v("by_name", x.byName), v("list", x.list), v("head", x.head); }
template <class V> void Fields(V& v, Model& x)
{
    v("focus", x.focus), v("reps", x.reps), v("shown", x.shown), v("stat", x.stat), v("root", x.root), v("read_due", x.readDue);
    v("card", x.card), v("card_shown", x.cardShown), v("card_name", x.cardName), v("step_at", x.stepAt), v("card_at", x.cardAt);
}
} // namespace statusscreen

// Every struct with a list here (tests\unit\page_scene_test.cpp checks each list against its struct and prints the pins with
// FLVIBED_STATE_PINS=1).
#define FLV_MODEL_TYPES(X)                                                                                                     \
    X(screens::List) X(screens::CompareRow) X(screens::CompareBlock) X(screens::Place) X(screens::Here) X(screens::Quote)      \
    X(equiprules::Hp) X(finalrules::Deal) X(inforules::Run) X(inforules::Para) X(infobody::Body) X(infobody::Model)           \
    X(mlogscreen::Model) X(mlogscreen::DeathButton) X(mlogscreen::DeathModel) X(boardscreen::Row) X(boardscreen::Model)         \
    X(inventoryscreen::Item) X(inventoryscreen::Loadout) X(inventoryscreen::Shown) X(inventoryscreen::ShipFacts)              \
    X(inventoryscreen::Model) X(marketscreen::Row) X(marketscreen::Model) X(pricesscreen::Model) X(repairscreen::Row)          \
    X(repairscreen::Model) X(shiptradescreen::Offer) X(shiptradescreen::Stat) X(shiptradescreen::Model) X(statusscreen::Rep)  \
    X(statusscreen::Focus) X(statusscreen::Model)

// The pins (MSVC, x86 or FLV_ARCH_SIZE(x86, x64); FLVIBED_STATE_PINS=1 fltest prints them for the build's architecture:
// tests\unit\hud2_state_test.cpp page_models).
FLV_FIELDS_PIN(screens::List, 16, 4);
FLV_FIELDS_PIN(screens::CompareRow, FLV_ARCH_SIZE(76, 104), 4);
FLV_FIELDS_PIN(screens::CompareBlock, FLV_ARCH_SIZE(72, 104), 6);
FLV_FIELDS_PIN(screens::Place, FLV_ARCH_SIZE(56, 72), 4);
FLV_FIELDS_PIN(screens::Here, FLV_ARCH_SIZE(52, 72), 3);
FLV_FIELDS_PIN(screens::Quote, FLV_ARCH_SIZE(88, 112), 5);
FLV_FIELDS_PIN(equiprules::Hp, FLV_ARCH_SIZE(36, 56), 2);
FLV_FIELDS_PIN(finalrules::Deal, 24, 9);
FLV_FIELDS_PIN(inforules::Run, FLV_ARCH_SIZE(32, 40), 3);
FLV_FIELDS_PIN(inforules::Para, FLV_ARCH_SIZE(12, 24), 1);
FLV_FIELDS_PIN(infobody::Body, FLV_ARCH_SIZE(44, 64), 4);
FLV_FIELDS_PIN(infobody::Model, FLV_ARCH_SIZE(48, 72), 2);
FLV_FIELDS_PIN(mlogscreen::Model, FLV_ARCH_SIZE(128, 184), 8);
FLV_FIELDS_PIN(mlogscreen::DeathButton, FLV_ARCH_SIZE(44, 56), 6);
FLV_FIELDS_PIN(mlogscreen::DeathModel, FLV_ARCH_SIZE(140, 176), 5);
FLV_FIELDS_PIN(boardscreen::Row, FLV_ARCH_SIZE(128, 176), 7);
FLV_FIELDS_PIN(boardscreen::Model, FLV_ARCH_SIZE(840, 1136), 26);
FLV_FIELDS_PIN(inventoryscreen::Item, FLV_ARCH_SIZE(52, 64), 9);
FLV_FIELDS_PIN(inventoryscreen::Loadout, 16, 4);
FLV_FIELDS_PIN(inventoryscreen::Shown, FLV_ARCH_SIZE(280, 344), 36);
FLV_FIELDS_PIN(inventoryscreen::ShipFacts, 36, 9);
FLV_FIELDS_PIN(inventoryscreen::Model, FLV_ARCH_SIZE(504, 640), 27);
FLV_FIELDS_PIN(marketscreen::Row, FLV_ARCH_SIZE(140, 184), 17);
FLV_FIELDS_PIN(marketscreen::Model, FLV_ARCH_SIZE(608, 792), 61);
FLV_FIELDS_PIN(pricesscreen::Model, FLV_ARCH_SIZE(188, 248), 13);
FLV_FIELDS_PIN(repairscreen::Row, FLV_ARCH_SIZE(48, 56), 7);
FLV_FIELDS_PIN(repairscreen::Model, FLV_ARCH_SIZE(208, 288), 15);
FLV_FIELDS_PIN(shiptradescreen::Offer, FLV_ARCH_SIZE(60, 80), 5);
FLV_FIELDS_PIN(shiptradescreen::Stat, FLV_ARCH_SIZE(76, 104), 4);
FLV_FIELDS_PIN(shiptradescreen::Model, FLV_ARCH_SIZE(848, 1144), 29);
FLV_FIELDS_PIN(statusscreen::Rep, FLV_ARCH_SIZE(36, 48), 4);
FLV_FIELDS_PIN(statusscreen::Focus, FLV_ARCH_SIZE(336, 440), 16);
FLV_FIELDS_PIN(statusscreen::Model, FLV_ARCH_SIZE(720, 960), 23);