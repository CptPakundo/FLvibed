// The engine's transform product in the native bench's drawer (tools\bench\classic\engmath.h; audit 335_ "E2 part 4"):
// MulTransform's product, its translation and its sum order (the game's WORLD it reproduces is measured by frame_check.ps1); the
// 3D views' wire: TransformXform at 53-bit, the camera's view, the z-flipped Direct3D world.
#include "test.h"

#include "../../tools/bench/classic/engmath.h"

#include <cstring>

void Test_bench_engmath()
{
    using namespace classic::engmath;
    const Transform I = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
    const Transform T = {1, 0, 0, 0, 1, 0, 0, 0, 1, 2, 3, 4};
    const Transform R = {0, -1, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0}; // 90 degrees about z (column vectors)
    CHECK(MulTransform(I, T) == T);
    CHECK(MulTransform(T, I) == T);
    // A * B: B's translation through A's rotation, then A's translation
    const Transform RT = MulTransform(R, T);
    CHECK(RT[9] == -3 && RT[10] == 2 && RT[11] == 4);
    const Transform TR = MulTransform(T, R);
    CHECK(TR[9] == 2 && TR[10] == 3 && TR[11] == 4 && TR[1] == -1 && TR[3] == 1);
    // the order of the sums: (a + b) + c in floats, not a + (b + c): 1e8 + -1e8 + 1 = 1, 1e8 + (-1e8 + 1) = 0 in floats
    const Transform A = {1e8f, -1e8f, 1, 0, 1, 0, 0, 0, 1, 0, 0, 0};
    const Transform B = {1, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0, 0};
    CHECK(MulTransform(A, B)[0] == 1.0f); // (A0 B0 + A1 B3) + B6 A2

    // the 3D views' wire (frame_verb.cpp "the 3D views' wire"): bit for bit, so compared as bits (-0 is not +0)
    auto bits = [](float f) {
        unsigned u = 0;
        memcpy(&u, &f, 4);
        return u;
    };
    // TransformXform at 53-bit: (2^24 + 1) - 2^24 = 1 in doubles; a float sum loses the 1 (gives 0)
    const Transform X = {-1, 1, 1, 0, 1, 0, 0, 0, 1, 0, 0, 0};
    const float v[3] = {16777216.0f, 1.0f, 16777216.0f};
    CHECK(TransformXform53(X, v)[0] == 1.0f);
    CHECK(TransformXform53(T, v)[1] == 4.0f); // (y 1 through R4 1, plus t 3)
    // the world: transpose x diag(1, 1, -1, 1) summed from +0: the identity's (0, 2) is +0, where -R would give -0
    const auto W = D3DWorldFlipZ(I);
    CHECK(W[10] == -1.0f && W[0] == 1.0f && W[5] == 1.0f && W[15] == 1.0f);
    CHECK(bits(W[2]) == 0u && bits(W[8]) == 0u);
    const auto WT = D3DWorldFlipZ(T); // the translation in the last row, z negated
    CHECK(WT[12] == 2.0f && WT[13] == 3.0f && WT[14] == -4.0f);
    const auto WR = D3DWorldFlipZ(R); // row vectors: the 3 x 3 transposed
    CHECK(WR[1] == 1.0f && WR[4] == -1.0f);
    // the camera's view: R^T, -R^T t (the camera at (2, 3, 4) unrotated looks from there: -2, -3, -4)
    const Transform V = ViewOfCamera(T);
    CHECK(V[9] == -2.0f && V[10] == -3.0f && V[11] == -4.0f && V[0] == 1.0f);
    const Transform VR = ViewOfCamera(R);
    CHECK(VR[1] == 1.0f && VR[3] == -1.0f);
    // HD Edition 0.7.1's ship view, wirecap2_2026-12-05 wireH frame 2 (draw 164): camxf -> viewxf as the game logged it
    const Transform cam = {1, -0.0f, 0, 0, -4.37113883e-08f, 1, 0, -1, -4.37113883e-08f, 8000, 827.194519f, -50500.9805f};
    const Transform want = {1, 0, 0, -0.0f, -4.37113883e-08f, -1, 0, 1, -4.37113883e-08f, -8000, -50500.9805f, -827.196716f};
    const Transform got = ViewOfCamera(cam);
    bool same = true;
    for (int i = 0; i < 12; ++i)
        same = same && bits(got[i]) == bits(want[i]);
    CHECK(same);
}
