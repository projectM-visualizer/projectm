#include <gtest/gtest.h>

#include <Audio/Loudness.hpp>

#include <array>

using libprojectM::Audio::Loudness;
using libprojectM::Audio::SpectrumSamples;

TEST(Loudness, RecoversFromTimeGoingBackwards)
{
    std::array<float, SpectrumSamples> spectrum{};
    spectrum.fill(1.0f);

    Loudness loudness(Loudness::Band::Bass);
    uint32_t frame{0};
    for (; frame < 300; frame++)
    {
        loudness.Update(spectrum, 1.0 / 30.0, frame);
    }

    // Seek back by a minute, with a different volume.
    spectrum.fill(0.5f);
    loudness.Update(spectrum, -60.0, frame++);

    spectrum.fill(1.0f);
    for (; frame < 1200; frame++)
    {
        loudness.Update(spectrum, 1.0 / 30.0, frame);
    }

    EXPECT_NEAR(loudness.CurrentRelative(), 1.0f, 0.01f);
    EXPECT_NEAR(loudness.AverageRelative(), 1.0f, 0.01f);
}
