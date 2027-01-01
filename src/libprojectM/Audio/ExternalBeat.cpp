#include "Audio/ExternalBeat.hpp"

#include <algorithm>
#include <cmath>

namespace libprojectM {
namespace Audio {

namespace {

/**
 * Time in seconds in which a beat decays to 1/e of its strength, per band. Low frequencies sound longer
 * than high ones, so the bass decays slowest.
 */
constexpr std::array<float, 3> DecayTimes{0.18f, 0.12f, 0.08f};

/**
 * @brief Adjusts a per-frame smoothing rate given for 30 FPS to the actual frame time, like Loudness does.
 */
auto AdjustRateToFps(float rate, double secondsSinceLastFrame) -> float
{
    float const perSecondDecayRateAtFps1 = std::pow(rate, 30.0f);
    return std::pow(perSecondDecayRateAtFps1, static_cast<float>(secondsSinceLastFrame));
}

auto Clamp01(float value) -> float
{
    if (!(value > 0.0f)) // Also catches NaN.
    {
        return 0.0f;
    }
    return std::min(value, 1.0f);
}

} // namespace

void ExternalBeat::SetEnabled(bool enabled)
{
    if (enabled && !m_enabled)
    {
        // Drop a beat left over from before disabling. This can't be done in Update(), as beats triggered
        // between enabling and the next frame must not be lost.
        m_beatTriggered = false;
    }
    m_enabled = enabled;
}

auto ExternalBeat::Enabled() const -> bool
{
    return m_enabled;
}

void ExternalBeat::SetTempo(double beatsPerMinute, double beatPhase, Strengths strengths)
{
    std::lock_guard<std::mutex> lock(m_mutex);

    if (!(beatsPerMinute > 0.0)) // Also catches NaN.
    {
        m_beatsPerMinute = 0.0;
        m_phaseSet = false;
        return;
    }

    m_beatsPerMinute = std::min(beatsPerMinute, MaxTempo);

    beatPhase = std::isfinite(beatPhase) ? beatPhase - std::floor(beatPhase) : 0.0;
    m_beatPhase = beatPhase;
    m_phaseSet = true;
    m_tempoStrengths = ToArray(strengths);
}

void ExternalBeat::TriggerBeat(Strengths strengths)
{
    if (!m_enabled)
    {
        return;
    }

    std::lock_guard<std::mutex> lock(m_mutex);

    auto newStrengths = ToArray(strengths);
    if (m_beatTriggered)
    {
        // Several beats before the same frame: use the strongest one in each band.
        for (size_t band = 0; band < BandCount; band++)
        {
            m_triggeredStrengths[band] = std::max(m_triggeredStrengths[band], newStrengths[band]);
        }
    }
    else
    {
        m_triggeredStrengths = newStrengths;
    }
    m_beatTriggered = true;
}

void ExternalBeat::Update(double secondsSinceLastFrame)
{
    if (!m_enabled)
    {
        m_active = false;
        return;
    }

    if (!m_active)
    {
        ResetBands();
        m_active = true;
    }

    std::lock_guard<std::mutex> lock(m_mutex);

    const double frameTime = std::isfinite(secondsSinceLastFrame) ? std::max(secondsSinceLastFrame, 0.0) : 0.0;

    // Collect the beats happening in this frame.
    std::array<float, BandCount> beatStrengths{};
    if (m_beatTriggered.exchange(false))
    {
        beatStrengths = m_triggeredStrengths;
    }

    if (m_beatsPerMinute > 0.0)
    {
        bool tempoBeat{false};
        if (m_phaseSet)
        {
            // The phase was given for this frame.
            tempoBeat = m_beatPhase == 0.0;
            m_phaseSet = false;
        }
        else
        {
            m_beatPhase += frameTime * m_beatsPerMinute / 60.0;
            if (m_beatPhase >= 1.0)
            {
                // At low frame rates, several beats may have passed. These are combined into one.
                m_beatPhase -= std::floor(m_beatPhase);
                tempoBeat = true;
            }
        }

        if (tempoBeat)
        {
            for (size_t band = 0; band < BandCount; band++)
            {
                beatStrengths[band] = std::max(beatStrengths[band], m_tempoStrengths[band]);
            }
        }
    }

    for (size_t band = 0; band < BandCount; band++)
    {
        m_pulse[band] *= static_cast<float>(std::exp(-frameTime / DecayTimes[band]));
        m_pulse[band] = std::max(m_pulse[band], beatStrengths[band]);

        m_current[band] = QuietLevel + (BeatLevel - QuietLevel) * m_pulse[band];

        // Same smoothing as in Loudness: rises faster than it falls.
        float const rate = AdjustRateToFps(m_current[band] > m_average[band] ? 0.2f : 0.5f, frameTime);
        m_average[band] = m_average[band] * rate + m_current[band] * (1.0f - rate);
    }
}

auto ExternalBeat::Active() const -> bool
{
    return m_active;
}

void ExternalBeat::Apply(FrameAudioData& data) const
{
    data.bass = m_current[0];
    data.mid = m_current[1];
    data.treb = m_current[2];

    data.bassAtt = m_average[0];
    data.midAtt = m_average[1];
    data.trebAtt = m_average[2];
}

auto ExternalBeat::ToArray(const Strengths& strengths) -> std::array<float, BandCount>
{
    return {Clamp01(strengths.bass), Clamp01(strengths.mid), Clamp01(strengths.treble)};
}

void ExternalBeat::ResetBands()
{
    m_pulse.fill(0.0f);
    m_current.fill(1.0f);
    m_average.fill(1.0f);
}

} // namespace Audio
} // namespace libprojectM
