#include <Audio/ExternalBeat.hpp>
#include <Audio/PCM.hpp>

#include <gtest/gtest.h>

#include <atomic>
#include <cmath>
#include <limits>
#include <thread>
#include <vector>

using libprojectM::Audio::ExternalBeat;
using libprojectM::Audio::FrameAudioData;
using libprojectM::Audio::PCM;

namespace {

constexpr float Quiet = ExternalBeat::QuietLevel;
constexpr float Full = ExternalBeat::BeatLevel;

auto Frame(ExternalBeat& beat, double seconds) -> FrameAudioData
{
    beat.Update(seconds);
    FrameAudioData data{};
    beat.Apply(data);
    return data;
}

/**
 * @brief Adds a 440 Hz tone and broadband clicks with the given volume, then renders a frame at 60 FPS.
 */
auto AudioFrame(PCM& pcm, uint32_t frame, float volume) -> FrameAudioData
{
    constexpr uint32_t samplesPerFrame = 735;

    std::vector<float> samples(samplesPerFrame);
    for (uint32_t sample = 0; sample < samplesPerFrame; sample++)
    {
        auto const position = static_cast<float>(sample);
        samples[sample] = volume * (0.5f * std::sin(position * 0.0626f) + (sample % 100 == 0 ? 0.5f : 0.0f));
    }
    pcm.Add(samples.data(), 1, samplesPerFrame);
    pcm.UpdateFrameAudioData(1.0 / 60.0, frame);
    return pcm.GetFrameAudioData();
}

} // namespace


TEST(ExternalBeat, DisabledByDefault)
{
    ExternalBeat beat;
    EXPECT_FALSE(beat.Enabled());

    beat.TriggerBeat({1.0f, 1.0f, 1.0f});
    beat.Update(1.0 / 60.0);
    EXPECT_FALSE(beat.Active());
}


TEST(ExternalBeat, EnablingTakesEffectInNextUpdate)
{
    ExternalBeat beat;
    beat.SetEnabled(true);
    EXPECT_TRUE(beat.Enabled());
    EXPECT_FALSE(beat.Active());

    beat.Update(1.0 / 60.0);
    EXPECT_TRUE(beat.Active());

    beat.SetEnabled(false);
    EXPECT_FALSE(beat.Enabled());
    EXPECT_TRUE(beat.Active());

    beat.Update(1.0 / 60.0);
    EXPECT_FALSE(beat.Active());
}


TEST(ExternalBeat, EnablingStartsNeutralAndDecaysToQuietLevel)
{
    ExternalBeat beat;
    beat.SetEnabled(true);

    // No time has passed yet, so the attenuated values are still at their initial value.
    auto data = Frame(beat, 0.0);
    EXPECT_FLOAT_EQ(data.bassAtt, 1.0f);
    EXPECT_FLOAT_EQ(data.midAtt, 1.0f);
    EXPECT_FLOAT_EQ(data.trebAtt, 1.0f);

    for (int frame = 0; frame < 300; frame++)
    {
        data = Frame(beat, 1.0 / 60.0);
    }

    EXPECT_FLOAT_EQ(data.bass, Quiet);
    EXPECT_FLOAT_EQ(data.mid, Quiet);
    EXPECT_FLOAT_EQ(data.treb, Quiet);
    EXPECT_NEAR(data.bassAtt, Quiet, 0.001f);
    EXPECT_NEAR(data.trebAtt, Quiet, 0.001f);
}


TEST(ExternalBeat, TriggeredBeatRaisesBandsAndDecays)
{
    ExternalBeat beat;
    beat.SetEnabled(true);

    beat.TriggerBeat({1.0f, 1.0f, 1.0f});
    auto data = Frame(beat, 1.0 / 60.0);

    EXPECT_FLOAT_EQ(data.bass, Full);
    EXPECT_FLOAT_EQ(data.mid, Full);
    EXPECT_FLOAT_EQ(data.treb, Full);

    // The attenuated values follow, but slower.
    EXPECT_GT(data.bassAtt, 1.0f);
    EXPECT_LT(data.bassAtt, Full);

    data = Frame(beat, 0.1);

    // Bass decays slowest, treble fastest.
    EXPECT_LT(data.bass, Full);
    EXPECT_GT(data.bass, data.mid);
    EXPECT_GT(data.mid, data.treb);
    EXPECT_GT(data.treb, Quiet);

    // A beat is only added once.
    for (int frame = 0; frame < 120; frame++)
    {
        data = Frame(beat, 1.0 / 60.0);
    }
    EXPECT_NEAR(data.bass, Quiet, 0.0001f);
}


TEST(ExternalBeat, BeatStrengths)
{
    ExternalBeat beat;
    beat.SetEnabled(true);

    beat.TriggerBeat({0.5f, 0.0f, 2.0f});
    auto data = Frame(beat, 1.0);

    EXPECT_FLOAT_EQ(data.bass, Quiet + 0.5f * (Full - Quiet));
    EXPECT_FLOAT_EQ(data.mid, Quiet);
    EXPECT_FLOAT_EQ(data.treb, Full); // Clamped to 1.0.

    // Invalid strengths add no beat.
    beat.TriggerBeat({-1.0f, std::numeric_limits<float>::quiet_NaN(), 0.0f});
    data = Frame(beat, 10.0);
    EXPECT_FLOAT_EQ(data.bass, Quiet);
    EXPECT_FLOAT_EQ(data.mid, Quiet);
    EXPECT_FLOAT_EQ(data.treb, Quiet);
}


TEST(ExternalBeat, SeveralTriggersBeforeOneFrameUseStrongest)
{
    ExternalBeat beat;
    beat.SetEnabled(true);

    beat.TriggerBeat({0.2f, 1.0f, 0.0f});
    beat.TriggerBeat({1.0f, 0.2f, 0.0f});
    auto data = Frame(beat, 1.0);

    EXPECT_FLOAT_EQ(data.bass, Full);
    EXPECT_FLOAT_EQ(data.mid, Full);
    EXPECT_FLOAT_EQ(data.treb, Quiet);
}


TEST(ExternalBeat, TempoAddsBeatsOnWholeBeats)
{
    ExternalBeat beat;
    beat.SetEnabled(true);

    // 120 BPM with 8 frames per second: a beat every 4 frames. Phase 0 puts the first beat on the next frame.
    beat.SetTempo(120.0, 0.0, {1.0f, 0.0f, 0.0f});

    for (int frame = 0; frame < 13; frame++)
    {
        auto data = Frame(beat, 0.125);
        if (frame % 4 == 0)
        {
            EXPECT_FLOAT_EQ(data.bass, Full) << "frame " << frame;
        }
        else
        {
            EXPECT_LT(data.bass, Full) << "frame " << frame;
        }
        EXPECT_FLOAT_EQ(data.mid, Quiet) << "frame " << frame;
    }
}


TEST(ExternalBeat, TempoPhase)
{
    ExternalBeat beat;
    beat.SetEnabled(true);

    // Half-way into a beat at the next frame, so the beat is 2 frames later.
    beat.SetTempo(120.0, 2.5, {1.0f, 1.0f, 1.0f});

    EXPECT_LT(Frame(beat, 0.125).bass, Full);
    EXPECT_LT(Frame(beat, 0.125).bass, Full);
    EXPECT_FLOAT_EQ(Frame(beat, 0.125).bass, Full);
    EXPECT_LT(Frame(beat, 0.125).bass, Full);
}


TEST(ExternalBeat, LowFrameRateCombinesBeats)
{
    ExternalBeat beat;
    beat.SetEnabled(true);
    beat.SetTempo(600.0, 0.5, {1.0f, 1.0f, 1.0f});

    EXPECT_LT(Frame(beat, 1.0).bass, Full); // Phase set for this frame.
    EXPECT_FLOAT_EQ(Frame(beat, 1.0).bass, Full); // 10 beats passed, one is shown.
}


TEST(ExternalBeat, ZeroTempoStopsBeats)
{
    ExternalBeat beat;
    beat.SetEnabled(true);
    beat.SetTempo(120.0, 0.0, {1.0f, 1.0f, 1.0f});
    EXPECT_FLOAT_EQ(Frame(beat, 0.125).bass, Full);

    beat.SetTempo(0.0, 0.0, {1.0f, 1.0f, 1.0f});
    for (int frame = 0; frame < 40; frame++)
    {
        EXPECT_LT(Frame(beat, 0.125).bass, Full) << "frame " << frame;
    }

    beat.SetTempo(std::numeric_limits<double>::quiet_NaN(), 0.0, {1.0f, 1.0f, 1.0f});
    EXPECT_LT(Frame(beat, 0.125).bass, Full);
}


TEST(ExternalBeat, ReenablingResets)
{
    ExternalBeat beat;
    beat.SetEnabled(true);
    beat.TriggerBeat({1.0f, 1.0f, 1.0f});
    Frame(beat, 0.01);

    beat.SetEnabled(false);
    beat.TriggerBeat({1.0f, 1.0f, 1.0f}); // Ignored while disabled.
    beat.Update(0.01);

    beat.SetEnabled(true);
    auto const data = Frame(beat, 0.0);
    EXPECT_FLOAT_EQ(data.bass, Quiet);
    EXPECT_FLOAT_EQ(data.bassAtt, 1.0f);
}


TEST(ExternalBeat, BeatTriggeredBeforeDisablingIsDropped)
{
    ExternalBeat beat;
    beat.SetEnabled(true);
    beat.Update(0.01);

    beat.TriggerBeat({1.0f, 1.0f, 1.0f});
    beat.SetEnabled(false);
    beat.Update(0.01);

    beat.SetEnabled(true);
    EXPECT_FLOAT_EQ(Frame(beat, 0.01).bass, Quiet);
}


TEST(ExternalBeat, EnablingAgainKeepsState)
{
    ExternalBeat beat;
    beat.SetEnabled(true);
    beat.TriggerBeat({1.0f, 1.0f, 1.0f});
    beat.SetEnabled(true);
    auto const first = Frame(beat, 0.01);
    EXPECT_FLOAT_EQ(first.bass, Full);

    beat.SetEnabled(true);
    auto const second = Frame(beat, 0.01);
    EXPECT_GT(second.bass, 1.2f);
    EXPECT_GT(second.bassAtt, first.bassAtt);
}


TEST(ExternalBeat, RecoversFromInvalidFrameTimesAndPhases)
{
    ExternalBeat beat;
    beat.SetEnabled(true);

    for (double const invalid : {std::numeric_limits<double>::quiet_NaN(),
                                 std::numeric_limits<double>::infinity(),
                                 -std::numeric_limits<double>::infinity(),
                                 -1.0})
    {
        beat.SetTempo(120.0, invalid, {1.0f, 1.0f, 1.0f});
        for (int frame = 0; frame < 3; frame++)
        {
            auto const data = Frame(beat, invalid);
            EXPECT_TRUE(std::isfinite(data.bass)) << invalid;
            EXPECT_TRUE(std::isfinite(data.bassAtt)) << invalid;
        }

        // Still adds beats: 2 per second.
        int beats{0};
        for (int frame = 0; frame < 80; frame++)
        {
            beats += Frame(beat, 0.125).bass == Full ? 1 : 0;
        }
        EXPECT_EQ(beats, 20) << invalid;
    }
}


TEST(ExternalBeat, AverageIsCloseToNeutralAtTypicalTempo)
{
    ExternalBeat beat;
    beat.SetEnabled(true);
    beat.SetTempo(128.0, 0.0, {1.0f, 1.0f, 1.0f});

    double sum{};
    const int frames = 60 * 30;
    for (int frame = 0; frame < frames; frame++)
    {
        sum += Frame(beat, 1.0 / 60.0).bass;
    }

    // Presets expect values around 1.0 on average.
    EXPECT_NEAR(sum / frames, 1.0, 0.1);
}


TEST(ExternalBeat, PCMUsesExternalBeatValues)
{
    PCM pcm;
    uint32_t frame{0};

    EXPECT_FALSE(pcm.ExternalBeat().Enabled());
    for (; frame < 600; frame++)
    {
        AudioFrame(pcm, frame, 0.5f);
    }
    auto const internal = AudioFrame(pcm, frame++, 0.5f);
    EXPECT_NEAR(internal.bass, 1.0f, 0.1f);

    pcm.ExternalBeat().SetEnabled(true);
    pcm.ExternalBeat().TriggerBeat({1.0f, 0.0f, 1.0f});

    // Not in effect until the next frame.
    EXPECT_FLOAT_EQ(pcm.GetFrameAudioData().bass, internal.bass);

    auto const external = AudioFrame(pcm, frame++, 0.5f);
    EXPECT_FLOAT_EQ(external.bass, Full);
    EXPECT_FLOAT_EQ(external.mid, Quiet);
    EXPECT_FLOAT_EQ(external.treb, Full);
    EXPECT_FLOAT_EQ(external.vol, (2.0f * Full + Quiet) * 0.333f);
    EXPECT_FLOAT_EQ(external.volAtt, (external.bassAtt + external.midAtt + external.trebAtt) * 0.333f);

    // Waveform and spectrum still come from the audio data.
    EXPECT_EQ(external.waveformLeft, internal.waveformLeft);
    EXPECT_EQ(external.spectrumLeft, internal.spectrumLeft);
    EXPECT_GT(external.spectrumLeft[1], 0.0f);

    // The frame time is used for the decay, so the values change from frame to frame.
    EXPECT_LT(AudioFrame(pcm, frame++, 0.5f).bass, Full);
}


/**
 * The averages used by the internal beat detection aren't updated while using external beats. After switching
 * back, the values must be around 1.0 immediately, even if the audio volume changed or no average exists yet.
 */
TEST(ExternalBeat, PCMRestartsBeatDetectionAfterDisabling)
{
    for (uint32_t const internalFrames : {0u, 600u})
    {
        for (float const volume : {0.05f, 1.0f})
        {
            PCM pcm;
            uint32_t frame{0};
            for (; frame < internalFrames; frame++)
            {
                AudioFrame(pcm, frame, volume < 0.5f ? 1.0f : 0.05f);
            }

            pcm.ExternalBeat().SetEnabled(true);
            for (uint32_t end = frame + 100; frame < end; frame++)
            {
                AudioFrame(pcm, frame, volume);
            }

            pcm.ExternalBeat().SetEnabled(false);
            for (uint32_t end = frame + 300; frame < end; frame++)
            {
                auto const data = AudioFrame(pcm, frame, volume);
                for (float const value : {data.bass, data.mid, data.treb, data.bassAtt, data.midAtt, data.trebAtt})
                {
                    ASSERT_NEAR(value, 1.0f, 0.1f) << "frame " << frame << ", volume " << volume;
                }
            }
        }
    }
}


/**
 * Calls the setters from two threads while rendering. Mainly useful with ThreadSanitizer.
 */
TEST(ExternalBeat, ConcurrentAccess)
{
    PCM pcm;
    std::atomic_bool stop{false};

    std::thread toggle([&]() {
        bool enabled{true};
        while (!stop)
        {
            pcm.ExternalBeat().SetEnabled(enabled);
            enabled = !pcm.ExternalBeat().Enabled();
            std::this_thread::yield();
        }
    });
    std::thread beats([&]() {
        while (!stop)
        {
            pcm.ExternalBeat().TriggerBeat({1.0f, 0.5f, 0.0f});
            pcm.ExternalBeat().SetTempo(120.0, 0.25, {0.0f, 0.5f, 1.0f});
            std::this_thread::yield();
        }
    });

    for (uint32_t frame = 0; frame < 2000; frame++)
    {
        // Without audio data, the internal beat detection always returns 1.0.
        pcm.UpdateFrameAudioData(1.0 / 60.0, frame);
        auto const data = pcm.GetFrameAudioData();
        for (float const value : {data.bass, data.mid, data.treb, data.bassAtt, data.midAtt, data.trebAtt})
        {
            EXPECT_GE(value, Quiet);
            EXPECT_LE(value, Full);
        }
    }

    stop = true;
    toggle.join();
    beats.join();
}
