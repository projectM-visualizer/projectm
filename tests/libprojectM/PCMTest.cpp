#include <gtest/gtest.h>

#include <Audio/AudioConstants.hpp>
#include <Audio/PCM.hpp>

#include <projectM-4/audio.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

TEST(PCM, MaxSamplesIsStoredBufferSize)
{
    EXPECT_EQ(projectm_pcm_get_max_samples(), static_cast<unsigned int>(libprojectM::Audio::AudioBufferSamples));
}

/**
 * A single damaged buffer must not break beat detection for the rest of the session.
 */
TEST(PCM, RecoversFromInvalidSamples)
{
    constexpr uint32_t samplesPerFrame = 735;

    for (float const invalid : {std::numeric_limits<float>::quiet_NaN(),
                                std::numeric_limits<float>::infinity(),
                                -std::numeric_limits<float>::infinity(),
                                1.0e38f})
    {
        libprojectM::Audio::PCM pcm;

        std::vector<float> const damaged(samplesPerFrame * 2, invalid);
        pcm.Add(damaged.data(), 2, samplesPerFrame);
        pcm.UpdateFrameAudioData(1.0 / 60.0, 0);

        size_t position{0};
        for (uint32_t frame = 1; frame < 3000; frame++)
        {
            std::vector<float> music(samplesPerFrame * 2);
            for (auto& sample : music)
            {
                sample = 0.5f * std::sin(static_cast<float>(position++) * 0.02f);
            }
            pcm.Add(music.data(), 2, samplesPerFrame);
            pcm.UpdateFrameAudioData(1.0 / 60.0, frame);
        }

        auto const data = pcm.GetFrameAudioData();
        EXPECT_NEAR(data.bass, 1.0f, 0.5f) << invalid;
        EXPECT_NEAR(data.bassAtt, 1.0f, 0.5f) << invalid;
        EXPECT_TRUE(std::isfinite(data.vol)) << invalid;
    }
}
