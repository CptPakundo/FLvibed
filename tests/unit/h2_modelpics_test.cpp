// modules\hud\src\h2\h2_modelpics.*: a threat's own model as pictures. A made dart (the same left and right) is baked from 54 views, one
// with a fin on one side from 92; from any side the face drawn points its nose where the ship's points, within the views' step; the store
// hands an ask out once, writes a picture into the room it took (the atlas does not grow), and gives a place to another model only when
// its own was not wanted for a second.
#include "../../modules/hud/src/h2/h2_modelpics.h"

#include "test.h"

#include <algorithm>
#include <cmath>

static shipshape::Model Dart(bool fin)
{
    shipshape::Model m;
    m.why = shipshape::Why::None, m.file = "dart";
    m.points = {{{0, 0, -10}}, {{-6, 0, 8}}, {{6, 0, 8}}, {{0, 3, 8}}};
    m.tris = {0, 1, 2, 0, 1, 3, 0, 2, 3, 1, 2, 3};
    if (fin)
    {
        m.points.push_back({{14, 0, 0}});
        m.tris.insert(m.tris.end(), {0, 2, 4});
    }
    return m;
}

void Test_h2_modelpics()
{
    constexpr float H = 1080;
    const int rows = h2::ModelPics::RowsAt(H);
    CHECK(rows > 0 && rows * h2::ModelPics::kKept < h2::ModelSheet::kMost && h2::ModelPics::RowsAt(H, 256) * h2::ModelPics::kKept < 256);
    CHECK(!h2::ModelPics::RowsAt(H, 0));
    for (const bool fin : {false, true})
    {
        h2::ModelPic pic;
        h2::BakeModelPic(Dart(fin), {1, true, 32}, rows, pic);
        CHECK(pic.ok() && pic.px == 32 && pic.mirrored == !fin && pic.h <= rows);
        CHECK(pic.views.size() == static_cast<size_t>(fin ? h2::kModelViews : h2::kModelStored));
        if (!pic.ok() || fin) // (a face names its cell only where the left side is the right side's mirror)
            continue;
        float worst = 0;
        for (int yaw = -180; yaw < 180; yaw += 7)
            for (int pitch = -88; pitch <= 88; pitch += 11)
                for (int roll = 0; roll < 360; roll += 45)
                {
                    h2::Eye e;
                    e.yaw = static_cast<float>(yaw), e.pitch = static_cast<float>(pitch), e.roll = static_cast<float>(roll);
                    const h2::ModelFace f = h2::FaceOf(pic, e, {0, 0, 1}, {0, 1, 0});
                    // the nose and the top as drawn (the view's own, mirrored, then turned) against the ship's own
                    const h2::ModelView& v = pic.views[static_cast<size_t>(f.view)];
                    const h2::V3 n = h2::SeenBy(e, {0, 0, 1}), u = h2::SeenBy(e, {0, 1, 0});
                    for (const auto& [was, is] : {std::pair<h2::P, h2::V3>{v.ahead, n}, {v.up, u}})
                    {
                        const h2::P a{f.flip ? -was.x : was.x, was.y}, t{a.x * f.co - a.y * f.si, a.x * f.si + a.y * f.co};
                        worst = std::max(worst, std::hypot(t.x - is.x, t.y - is.y));
                    }
                }
        CHECK(worst < 0.30f); // (16 degrees, the farthest a direction stands from its view: 0.28)
    }
    // no triangle, no model: no picture, and why
    {
        shipshape::Model none;
        h2::ModelPic pic;
        h2::BakeModelPic(none, {1, true, 32}, rows, pic);
        CHECK(!pic.ok() && !pic.why.empty());
    }
    // more triangles than a view may cost: no picture, and why, with nothing drawn
    {
        shipshape::Model heavy = Dart(false);
        const std::vector<uint32_t> four = heavy.tris;
        while (static_cast<double>(heavy.tris.size()) / 3 * h2::kTriWork <= h2::kCellMost)
            heavy.tris.insert(heavy.tris.end(), four.begin(), four.end()), heavy.tris.insert(heavy.tris.end(), heavy.tris.begin(), heavy.tris.end() - 12);
        h2::ModelPic pic;
        h2::BakeModelPic(heavy, {1, true, 32}, rows, pic);
        CHECK(!pic.ok() && pic.why.find("too heavy") != std::string::npos);
    }
    // the store
    h2::ModelPics store;
    h2::ModelAt at;
    h2::ModelAsk ask, next;
    CHECK(!store.Next(next)); // (no frame yet)
    store.Step(H);
    CHECK(!store.Sheet().h); // (nothing asked: no texture)
    double t = 10;
    for (uint32_t i = 0; i < h2::ModelPics::kKept; ++i)
    {
        ask = {i + 1, true, 24};
        CHECK(!store.Want(ask, t, at) && store.Sheet().h == h2::ModelSheet::kEngineRows + rows * h2::ModelPics::kKept);
        CHECK(store.Next(next) && next == ask && !store.Next(next));
        h2::ModelPic pic;
        h2::BakeModelPic(Dart(false), next, store.Rows(), pic);
        store.Put(std::move(pic));
        CHECK(!store.Want(ask, t, at)); // (baked, not shown)
        store.Step(H);
        CHECK(store.Want(ask, t, at) && at.pic && at.stamp && at.sheetH == store.Sheet().h && at.y == store.Sheet().band[1 + i].y);
    }
    ask = {99, true, 24};
    CHECK(!store.Want(ask, t + 0.5, at) && !store.Next(next)); // (every place in use)
    CHECK(!store.Want(ask, t + 2, at) && store.Next(next) && next == ask);
    h2::ModelPic refused;
    refused.ask = ask, refused.why = "no file";
    store.Put(std::move(refused));
    CHECK(!store.Want(ask, t + 4, at) && !store.Next(next)); // (asked once)
    // a baking whose place went to another model, or on another screen, is of no use
    CHECK(store.Waits({6, true, 24}, store.Rows()) && !store.Waits({1, true, 24}, store.Rows()) && !store.Waits({6, true, 24}, store.Rows() + 1));
    // another screen: a picture baked for the one before is asked for again, never refused
    ask = {2, true, 24};
    h2::ModelPic old;
    h2::BakeModelPic(Dart(false), ask, rows, old);
    store.Step(2 * H);
    CHECK(store.Rows() > rows && !store.Want(ask, t + 4, at) && store.Next(next));
    store.Put(std::move(old));
    CHECK(!store.Want(ask, t + 4, at) && store.Next(next) && next == ask);
    // a device with no such texture: stand-ins and no texture, the reason in the report; another device: as before
    store.Device(h2::ModelSheet::kMost, "refused");
    CHECK(!store.Want({3, true, 24}, t + 4, at) && !store.Next(next) && !store.Sheet().h && store.Text().find("refused") != std::string::npos);
    store.Device(h2::ModelSheet::kMost, "");
    CHECK(!store.Want({3, true, 24}, t + 4, at) && store.Next(next) && store.Sheet().h);
}
