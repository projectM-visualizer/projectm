#include <Audio/ExternalBeat.hpp>

#include <gtest/gtest.h>

#include <cmath>
#include <limits>

using libprojectM::Audio::ExternalBeat;
using libprojectM::Audio::FrameAudioData;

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

} // namespace


TEST(ExternalBeat, DisabledDoesNotChangeAudioData)
{
    ExternalBeat beat;
    EXPECT_FALSE(beat.Enabled());

    beat.TriggerBeat({1.0f, 1.0f, 1.0f});
    beat.Update(1.0 / 60.0);

    FrameAudioData data{};
    data.bass = 0.5f;
    data.mid = 0.6f;
    data.treb = 0.7f;
    data.bassAtt = 0.8f;
    data.vol = 0.9f;
    beat.Apply(data);

    EXPECT_FLOAT_EQ(data.bass, 0.5f);
    EXPECT_FLOAT_EQ(data.mid, 0.6f);
    EXPECT_FLOAT_EQ(data.treb, 0.7f);
    EXPECT_FLOAT_EQ(data.bassAtt, 0.8f);
    EXPECT_FLOAT_EQ(data.vol, 0.9f);
}


TEST(ExternalBeat, EnablingStartsNeutralAndDecaysToQuietLevel)
{
    ExternalBeat beat;
    beat.SetEnabled(true);
    EXPECT_TRUE(beat.Enabled());

    FrameAudioData data{};
    beat.Apply(data);
    EXPECT_FLOAT_EQ(data.bass, 1.0f);
    EXPECT_FLOAT_EQ(data.midAtt, 1.0f);
    EXPECT_FLOAT_EQ(data.vol, 0.999f);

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
    EXPECT_FLOAT_EQ(data.vol, (3.0f * Full) * 0.333f);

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
    FrameAudioData data{};
    beat.Apply(data);
    EXPECT_FLOAT_EQ(data.bass, 1.0f);
    EXPECT_FLOAT_EQ(data.bassAtt, 1.0f);

    EXPECT_FLOAT_EQ(Frame(beat, 0.01).bass, Quiet);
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
