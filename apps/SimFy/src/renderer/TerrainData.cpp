// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

#include <renderer/TerrainData.h>

#include <QtConcurrent/QtConcurrentMap>
#include <algorithm>
#include <cmath>
#include <numeric>

namespace EvH::SimFy::Rendering {

namespace {

constexpr int kHeightSize = 1024;
constexpr int kDetailSize = 256;

// ---- Noise ----------------------------------------------------------------

std::uint32_t hash(int x, int y, std::uint32_t seed)
{
    std::uint32_t h = seed ^ (std::uint32_t(x) * 0x8da6b343U) ^ (std::uint32_t(y) * 0xd8163841U);
    h ^= h >> 13;
    h *= 0x5bd1e995U;
    h ^= h >> 15;
    return h;
}

/// Uniform in [0, 1)
float hash01(int x, int y, std::uint32_t seed)
{
    return float(hash(x, y, seed) & 0xFFFFFFU) / float(0x1000000);
}

float fade(float t)
{
    return t * t * t * (t * (t * 6.0F - 15.0F) + 10.0F); // quintic
}

float lerp(float a, float b, float t)
{
    return a + (b - a) * t;
}

float smoothstep(float edge0, float edge1, float x)
{
    const float t = std::clamp((x - edge0) / (edge1 - edge0), 0.0F, 1.0F);
    return t * t * (3.0F - 2.0F * t);
}

/// Value noise in [0, 1). With @p period > 0 it tiles every @p period units.
float valueNoise(float x, float y, std::uint32_t seed, int period = 0)
{
    const float fx = std::floor(x);
    const float fy = std::floor(y);
    int         x0 = int(fx);
    int         y0 = int(fy);
    int         x1 = x0 + 1;
    int         y1 = y0 + 1;
    if (period > 0) {
        auto wrap = [period](int v) { return ((v % period) + period) % period; };
        x0        = wrap(x0);
        y0        = wrap(y0);
        x1        = wrap(x1);
        y1        = wrap(y1);
    }
    const float u = fade(x - fx);
    const float v = fade(y - fy);
    return lerp(lerp(hash01(x0, y0, seed), hash01(x1, y0, seed), u),
                lerp(hash01(x0, y1, seed), hash01(x1, y1, seed), u), v);
}

/// Fractal Brownian motion: octaves of value noise, normalized to [0, 1).
float fbm(float x, float y, std::uint32_t seed, int octaves, int period = 0)
{
    float sum = 0.0F, amplitude = 1.0F, total = 0.0F;
    for (int o = 0; o < octaves; ++o) {
        sum += amplitude * valueNoise(x, y, seed + std::uint32_t(o) * 101U, period);
        total += amplitude;
        x *= 2.0F;
        y *= 2.0F;
        period *= 2;
        amplitude *= 0.5F;
    }
    return sum / total;
}

// ---- Rocks ----------------------------------------------------------------

/// One size class of rocks, scattered on a jittered grid (at most one per cell).
struct RockLayer
{
    float         cell;        ///< cell size; must be >= 1.25 * maxRadius
    float         probability; ///< chance that a cell holds a rock
    float         minRadius;
    float         maxRadius;
    float         heightFactor; ///< dome height / radius
    float         bury;         ///< sunk into the sand by this fraction of the radius
    std::uint32_t seed;
};

constexpr RockLayer kPebbles{0.3F, 0.30F, 0.03F, 0.09F, 0.6F, 0.10F, 1001U};
constexpr RockLayer kBoulders{2.0F, 0.35F, 0.12F, 0.40F, 0.55F, 0.15F, 2002U};

/// Height of the tallest rock of @p layer covering (x, z), or 0.
float rockHeight(float x, float z, const RockLayer &layer)
{
    const int cx   = int(std::floor(x / layer.cell));
    const int cz   = int(std::floor(z / layer.cell));
    float     best = 0.0F;

    for (int gz = cz - 1; gz <= cz + 1; ++gz) {
        for (int gx = cx - 1; gx <= cx + 1; ++gx) {
            if (hash01(gx, gz, layer.seed) > layer.probability) continue;

            const float px = (float(gx) + hash01(gx, gz, layer.seed + 1U)) * layer.cell;
            const float pz = (float(gz) + hash01(gx, gz, layer.seed + 2U)) * layer.cell;
            const float r = lerp(layer.minRadius, layer.maxRadius, hash01(gx, gz, layer.seed + 3U));
            // Keep rocks out from under the model
            if (std::hypot(px, pz) < TerrainData::kFlatRadius + r) continue;

            const float dx = x - px;
            const float dz = z - pz;
            // Irregular outline: radius varies with a per-rock noise field
            const float outline
                = 0.75F
                  + 0.5F
                        * valueNoise(dx / r * 2.5F + float(gx) * 7.3F,
                                     dz / r * 2.5F + float(gz) * 3.1F, layer.seed + 4U);
            const float rr = r * outline;
            const float d2 = (dx * dx + dz * dz) / (rr * rr);
            if (d2 >= 1.0F) continue;

            float h = r * layer.heightFactor * std::sqrt(1.0F - d2) - layer.bury * r;
            // Rough, faceted surface
            h *= 0.8F + 0.4F * valueNoise(x * 14.0F, z * 14.0F, layer.seed + 5U);
            best = std::max(best, h);
        }
    }
    return best;
}

// ---- Terrain ----------------------------------------------------------------

/// Terrain height (model radii) and rock coverage at world (x, z).
void sample(float x, float z, std::uint32_t seed, float *height, float *rock)
{
    // Rolling dunes plus broad hills toward the horizon
    const float dunes = (fbm(x / 7.0F, z / 7.0F, seed, 5) - 0.5F) * 1.0F
                        + (valueNoise(x / 22.0F, z / 22.0F, seed + 77U) - 0.5F) * 2.5F;
    // Flat where the model stands, blending into the dunes around it
    const float flat
        = smoothstep(TerrainData::kFlatRadius, TerrainData::kFlatRadius + TerrainData::kFlatBlend,
                     std::hypot(x, z));
    const float rocks = std::max(rockHeight(x, z, kPebbles), rockHeight(x, z, kBoulders));

    *height = dunes * flat + rocks;
    *rock   = smoothstep(0.004F, 0.03F, rocks);
}

} // namespace

TerrainData generateTerrain(std::uint32_t seed)
{
    TerrainData out;
    out.heightSize = kHeightSize;
    out.heightRock.resize(size_t(kHeightSize) * kHeightSize * 2);

    std::vector<int> rows(kHeightSize);
    std::iota(rows.begin(), rows.end(), 0);
    QtConcurrent::blockingMap(rows, [&out, seed](int j) {
        const float nz  = -1.0F + 2.0F * float(j) / float(kHeightSize - 1);
        const float z   = TerrainData::remap(nz) * TerrainData::kHalfSize;
        float      *row = out.heightRock.data() + size_t(j) * kHeightSize * 2;
        for (int i = 0; i < kHeightSize; ++i) {
            const float nx = -1.0F + 2.0F * float(i) / float(kHeightSize - 1);
            const float x  = TerrainData::remap(nx) * TerrainData::kHalfSize;
            sample(x, z, seed, &row[2 * i], &row[2 * i + 1]);
        }
    });

    // Tileable grain: lattice period 8 at the base octave
    out.detailSize = kDetailSize;
    out.detail.resize(size_t(kDetailSize) * kDetailSize);
    for (int j = 0; j < kDetailSize; ++j) {
        for (int i = 0; i < kDetailSize; ++i) {
            const float v = fbm(float(i) / kDetailSize * 8.0F, float(j) / kDetailSize * 8.0F,
                                seed + 999U, 5, 8);
            out.detail[size_t(j) * kDetailSize + i]
                = std::uint8_t(std::clamp(v, 0.0F, 1.0F) * 255.0F);
        }
    }
    return out;
}

} // namespace EvH::SimFy::Rendering
