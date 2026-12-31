#include <gtest/gtest.h>

#include <Renderer/MilkdropNoise.hpp>

#include <cstdint>
#include <vector>

namespace {

constexpr int size = 32;
constexpr int zoomFactor = 4;

/**
 * Gives access to the noise data, as creating the textures needs an OpenGL context.
 */
class NoiseData : public libprojectM::Renderer::MilkdropNoise
{
public:
    using MilkdropNoise::dwCubicInterpolate;
    using MilkdropNoise::generate3D;
};

} // namespace

/**
 * Only every zoomFactor-th texel in each direction is random, all others are interpolated between these.
 */
TEST(MilkdropNoise, VolumeIsSmoothedInAllDirections)
{
    auto const data = NoiseData::generate3D(size, zoomFactor);
    ASSERT_EQ(data.size(), static_cast<size_t>(size * size * size));

    // Interpolates between the four closest random texels on the line through the given texel.
    auto const interpolated = [&data](int index, int position, int stride) {
        int const lineStart = index - position * stride;
        int const base = (position / zoomFactor) * zoomFactor + size;
        auto const texel = [&](int offset) {
            return data[lineStart + ((base + offset) % size) * stride];
        };
        return NoiseData::dwCubicInterpolate(texel(-zoomFactor), texel(0), texel(zoomFactor), texel(2 * zoomFactor),
                                             static_cast<float>(position % zoomFactor) / static_cast<float>(zoomFactor));
    };

    int wrongTexels{0};
    for (int z = 0; z < size; z++)
    {
        for (int y = 0; y < size; y++)
        {
            for (int x = 0; x < size; x++)
            {
                int const index = z * size * size + y * size + x;

                // Smoothing is done along X first, then Y and finally Z.
                uint32_t expected{data[index]};
                if (z % zoomFactor != 0)
                {
                    expected = interpolated(index, z, size * size);
                }
                else if (y % zoomFactor != 0)
                {
                    expected = interpolated(index, y, size);
                }
                else if (x % zoomFactor != 0)
                {
                    expected = interpolated(index, x, 1);
                }

                if (data[index] != expected)
                {
                    wrongTexels++;
                }
            }
        }
    }

    EXPECT_EQ(wrongTexels, 0);
}
