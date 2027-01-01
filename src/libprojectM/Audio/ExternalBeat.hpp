#pragma once

#include "Audio/FrameAudioData.hpp"

#include <projectM-4/projectM_cxx_export.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <mutex>

namespace libprojectM {
namespace Audio {

/**
 * @brief Calculates synthetic bass, mid and treble values from beat information passed in by the application.
 *
 * Presets use the bass/mid/treb values as the loudness of each band relative to its long-term average:
 * 1.0 means no change, values up to about 1.3 louder and values down to about 0.7 quieter. If enabled,
 * this class replaces the values calculated from the audio spectrum with values that follow the beats
 * given by the application. Each beat raises the bands by the given strength, after which they decay
 * back to the quiet level, bass slowest and treble fastest. The attenuated values are smoothed the same
 * way as the ones calculated from the spectrum.
 *
 * Beats can be given either one by one as they happen, or as a tempo (BPM) and the current beat
 * phase, from which the beats are calculated with the frame times. Both can be combined.
 *
 * SetEnabled(), Enabled(), SetTempo() and TriggerBeat() can be called from any thread. Update(), Active()
 * and Apply() must only be called from the rendering thread.
 */
class PROJECTM_CXX_EXPORT ExternalBeat
{
public:
    /**
     * @brief The strength of a beat in each band, between 0.0 (no change) and 1.0 (full beat).
     */
    struct Strengths {
        float bass{1.0f};   //!< Beat strength in the bass band.
        float mid{1.0f};    //!< Beat strength in the middles band.
        float treble{1.0f}; //!< Beat strength in the treble band.
    };

    static constexpr float QuietLevel = 0.75f;  //!< Relative band loudness without a beat.
    static constexpr float BeatLevel = 1.3f;    //!< Relative band loudness of a full-strength beat.
    static constexpr double MaxTempo = 1000.0; //!< Tempos above this many beats per minute are capped.

    /**
     * @brief Enables or disables the synthetic beat values.
     *
     * Takes effect in the next call to Update(), which then also resets all bands to the neutral value
     * of 1.0. The tempo stays as it was set. Does not lock.
     * @param enabled True to replace the beat values calculated from the audio data.
     */
    void SetEnabled(bool enabled);

    /**
     * @brief Returns the last value set with SetEnabled(). Does not lock.
     * @return True if the synthetic beat values are enabled.
     */
    auto Enabled() const -> bool;

    /**
     * @brief Sets the tempo, from which beats are calculated automatically.
     * @param beatsPerMinute The tempo. 0 or less stops the automatic beats.
     * @param beatPhase The position within the current beat at the next frame, from 0.0 to 1.0.
     *                  0.0 means that the next frame is on the beat.
     * @param strengths The strength of the automatic beats in each band.
     */
    void SetTempo(double beatsPerMinute, double beatPhase, Strengths strengths);

    /**
     * @brief Adds a beat at the next frame. Ignored if the synthetic beat values are disabled.
     * @param strengths The strength of the beat in each band.
     */
    void TriggerBeat(Strengths strengths);

    /**
     * @brief Advances the beat values to the next frame.
     *
     * Must only be called once per frame. Only locks if the synthetic beat values are enabled.
     * @param secondsSinceLastFrame The time since the previous frame.
     */
    void Update(double secondsSinceLastFrame);

    /**
     * @brief Returns whether the synthetic values are used in the current frame.
     *
     * Only changes in Update(), so the result stays the same within a frame, even if another thread
     * calls SetEnabled() in the meantime.
     * @return True if the synthetic beat values were enabled in the last call to Update().
     */
    auto Active() const -> bool;

    /**
     * @brief Sets the bass, mid and treb values and their attenuated versions to the synthetic values.
     * @param data The audio data of the current frame.
     */
    void Apply(FrameAudioData& data) const;

private:
    static constexpr size_t BandCount = 3;

    static auto ToArray(const Strengths& strengths) -> std::array<float, BandCount>;

    void ResetBands();

    std::atomic_bool m_enabled{false};       //!< True if the synthetic values are used.
    std::atomic_bool m_beatTriggered{false}; //!< True if a beat was triggered for the next frame.

    std::mutex m_mutex; //!< Protects the tempo and the beat strengths passed in by the application.

    double m_beatsPerMinute{0.0};                  //!< Tempo of the automatic beats, 0 if disabled.
    double m_beatPhase{0.0};                       //!< Position within the current beat.
    bool m_phaseSet{false};                        //!< True if the phase was set and not yet used in a frame.
    std::array<float, BandCount> m_tempoStrengths{}; //!< Strengths of the automatic beats.

    std::array<float, BandCount> m_triggeredStrengths{}; //!< Strengths of the triggered beat.

    // Only used by the rendering thread, so these don't need to be protected.
    bool m_active{false};                     //!< True if the synthetic values are used in the current frame.
    std::array<float, BandCount> m_pulse{};   //!< Current beat envelope of each band, from 0.0 to 1.0.
    std::array<float, BandCount> m_current{}; //!< Current relative loudness of each band.
    std::array<float, BandCount> m_average{}; //!< Attenuated relative loudness of each band.
};

} // namespace Audio
} // namespace libprojectM
