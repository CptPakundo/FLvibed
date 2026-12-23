// engmath.h - the engine's own transform arithmetic, bit for bit, for the native bench's drawer (audit 335_ "E2 part 4"): a
// compound interface model's part is drawn at the world EngBase composed for its instance, and a difference of one float ulp
// in it moves an edge pixel at 1920 x 1080. Pure (no device, no game): tests\unit\bench_engmath_test.cpp.
#pragma once
#include <array>

namespace classic
{
namespace engmath
{
// FTransform as DALib holds it: a 3 x 3 for column vectors (D[row][col], 9 floats), then the translation (3 floats)
using Transform = std::array<float, 12>;

// x86math.dll's MulTransform (LAB_06F716F0; decomp src\x86math\x86math.cpp, its x87 sequence kept literally): Dst = A * B,
// the translation A's 3 x 3 times B's translation plus A's. Each element's products and sums in the sequence's own order, each
// rounded to a float (Direct3D 8 leaves the x87 at single precision; measured: ScaledBackground's parts at 1920 x 1080 hold
// the game's WORLD bit for bit with this order, 1.19e-7 off with another). EngBase's FUN_0661F250 composes a child instance's
// world as MulTransform(the parent's world, the child's local joint).
inline Transform MulTransform(const Transform& A, const Transform& B)
{
    Transform D{};
    // (volatile-free: MSVC does not contract float products into FMA without /fp:contract)
    D[0] = A[0] * B[0] + A[1] * B[3] + B[6] * A[2];
    D[1] = A[1] * B[4] + B[7] * A[2] + B[1] * A[0];
    D[2] = A[1] * B[5] + B[8] * A[2] + B[2] * A[0];
    D[9] = A[1] * B[10] + B[11] * A[2] + B[9] * A[0] + A[9];
    D[3] = A[4] * B[3] + A[3] * B[0] + A[5] * B[6];
    D[4] = A[5] * B[7] + A[4] * B[4] + A[3] * B[1];
    D[5] = A[5] * B[8] + A[4] * B[5] + A[3] * B[2];
    D[10] = B[11] * A[5] + B[10] * A[4] + B[9] * A[3] + A[10];
    D[6] = A[7] * B[3] + A[8] * B[6] + B[0] * A[6];
    D[7] = A[8] * B[7] + A[7] * B[4] + B[1] * A[6];
    D[8] = A[8] * B[8] + A[7] * B[5] + B[2] * A[6];
    D[11] = A[8] * B[11] + A[7] * B[10] + B[9] * A[6] + A[11];
    return D;
}

// The camera's view (its vt[0x40], 0x40F390): its pose's 3 x 3 transposed, the translation -R^T t through 3DMathEngine's
// MulVecByTranspose (decomp x86math.cpp 130-168: o0 = (M6 z + M3 y) + M0 x; o1 = (M7 z + M1 x) + M4 y; o2 = (M8 z + M2 x) + M5 y),
// each step a float (24-bit). Checked bit for bit on the 36 wire draws of wirecap_2026-12-05 (the view line's viewxf).
inline Transform ViewOfCamera(const Transform& C)
{
    Transform V{};
    V[0] = C[0], V[1] = C[3], V[2] = C[6];
    V[3] = C[1], V[4] = C[4], V[5] = C[7];
    V[6] = C[2], V[7] = C[5], V[8] = C[8];
    const float x = C[9], y = C[10], z = C[11];
    V[9] = -(C[6] * z + C[3] * y + C[0] * x);
    V[10] = -(C[7] * z + C[1] * x + C[4] * y);
    V[11] = -(C[8] * z + C[2] * x + C[5] * y);
    return V;
}

// x86math.dll's TransformXform (math vt+0x28; decomp x86math.cpp 984): a point through a transform, o = R v + t in the order
// o0 = ((R2 z + R1 y) + R0 x) + t0 (o1: R5 z, R3 x, R4 y; o2: R8 z, R6 x, R7 y), at the x87 precision of the caller, stored as
// floats. The 3D views' wire is built at 53-bit (ViewWireBuild 0x405B10 entered with cw 027F: wire.txt's `cw`); 24-bit misses
// 1-2 ulp on parts of every ship (wirecap2_2026-12-05: 506 of 506 parts exact at 53-bit, 126 at 24-bit). Every operand a double.
inline std::array<float, 3> TransformXform53(const Transform& T, const float v[3])
{
    const double x = v[0], y = v[1], z = v[2];
    const double o0 = (static_cast<double>(T[2]) * z + static_cast<double>(T[1]) * y) + static_cast<double>(T[0]) * x;
    const double o1 = (static_cast<double>(T[5]) * z + static_cast<double>(T[3]) * x) + static_cast<double>(T[4]) * y;
    const double o2 = (static_cast<double>(T[8]) * z + static_cast<double>(T[6]) * x) + static_cast<double>(T[7]) * y;
    return {static_cast<float>(o0 + static_cast<double>(T[9])), static_cast<float>(o1 + static_cast<double>(T[10])),
            static_cast<float>(o2 + static_cast<double>(T[11]))};
}

// A transform as the Direct3D world rp8 hands the device for the 3D views (ViewDrawObject 0x406510 with state 7 set): the
// row-vector 4 x 4 (the 3 x 3 transposed, the translation in the last row) times diag(1, 1, -1, 1) as a full 4 x 4 float
// product, each element's sum from +0 over k in order (so a zero term's sign decides a -0: fitted on the 36 wire draws of
// wirecap_2026-12-05, bit for bit; a plain negation of the third column gives -0 where the game has +0)
inline std::array<float, 16> D3DWorldFlipZ(const Transform& M)
{
    float T[16] = {M[0], M[3], M[6], 0, M[1], M[4], M[7], 0, M[2], M[5], M[8], 0, M[9], M[10], M[11], 1};
    static const float F[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, -1, 0, 0, 0, 0, 1};
    std::array<float, 16> P{};
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c)
        {
            float s = 0.0f;
            for (int k = 0; k < 4; ++k)
                s = s + T[4 * r + k] * F[4 * k + c];
            P[4 * r + c] = s;
        }
    return P;
}
} // namespace engmath
} // namespace classic
