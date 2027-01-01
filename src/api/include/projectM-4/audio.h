/**
 * @file audio.h
 * @copyright 2003-2025 projectM Team
 * @brief Functions to pass in audio data to libprojectM.
 * @since 4.0.0
 *
 * projectM -- Milkdrop-esque visualisation SDK
 * Copyright (C)2003-2024 projectM Team
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 * See 'LICENSE.txt' included within this release
 *
 */

#pragma once

#include "projectM-4/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Returns the maximum number of audio samples that can be stored.
 *
 * Each PCM data UpdateMeshSize should not exceed this number of samples. If more samples
 * are added, only this number of samples is stored and the remainder discarded.
 *
 * @return The number of audio samples that are stored, per channel.
 * @since 4.0.0
 */
PROJECTM_EXPORT unsigned int projectm_pcm_get_max_samples();

/**
 * @brief Adds 32-bit floating-point audio samples.
 *
 * This function is used to add new audio data to projectM's internal audio buffer. It is internally converted
 * to 2-channel float data, duplicating the channel.
 *
 * If stereo, the channel order in samples is LRLRLR.
 *
 * @param instance The projectM instance handle.
 * @param samples An array of PCM samples.
 *                Each sample is expected to be within the range -1 to 1.
 * @param count The number of audio samples in a channel.
 * @param channels If the buffer is mono or stereo.
 *                 Can be PROJECTM_MONO, PROJECTM_STEREO or the actual numerical channel count.
 * @since 4.0.0
 */
PROJECTM_EXPORT void projectm_pcm_add_float(projectm_handle instance, const float* samples,
                                            unsigned int count, projectm_channels channels);

/**
 * @brief Adds 16-bit integer audio samples.
 *
 * This function is used to add new audio data to projectM's internal audio buffer. It is internally converted
 * to 2-channel float data, duplicating the channel.
 *
 * If stereo, the channel order in samples is LRLRLR.
 *
 * @param instance The projectM instance handle.
 * @param samples An array of PCM samples.
 * @param count The number of audio samples in a channel.
 * @param channels If the buffer is mono or stereo.
 *                 Can be PROJECTM_MONO, PROJECTM_STEREO or the actual numerical channel count.
 * @since 4.0.0
 */
PROJECTM_EXPORT void projectm_pcm_add_int16(projectm_handle instance, const int16_t* samples,
                                            unsigned int count, projectm_channels channels);

/**
 * @brief Adds 8-bit unsigned integer audio samples.
 *
 * This function is used to add new audio data to projectM's internal audio buffer. It is internally converted
 * to 2-channel float data, duplicating the channel.
 *
 * If stereo, the channel order in samples is LRLRLR.
 *
 * @param instance The projectM instance handle.
 * @param samples An array of PCM samples.
 * @param count The number of audio samples in a channel.
 * @param channels If the buffer is mono or stereo.
 *                 Can be PROJECTM_MONO, PROJECTM_STEREO or the actual numerical channel count.
 * @since 4.0.0
 */
PROJECTM_EXPORT void projectm_pcm_add_uint8(projectm_handle instance, const uint8_t* samples,
                                            unsigned int count, projectm_channels channels);

/**
 * @brief Enables or disables beat values calculated from beat information passed in by the application.
 *
 * Presets use the bass, mid and treb values (and their attenuated versions bass_att, mid_att and
 * treb_att, plus vol and vol_att) as beat information. Normally, these are calculated from the audio
 * spectrum. Each value is the loudness of a frequency band relative to its long-term average: 1.0 means
 * no change, values up to about 1.3 mean louder and values down to about 0.7 quieter.
 *
 * If enabled, projectM calculates these values from the beats the application passes in with
 * projectm_trigger_external_beat() and projectm_set_external_beat_tempo() instead, for example from
 * a DJ application, a beat tracker or a tempo synchronization protocol like Ableton Link. Each beat
 * raises the bands to up to 1.3, depending on the beat strength, after which they decay to 0.75 until
 * the next beat. The bass decays slowest and the treble fastest.
 *
 * The audio data is still used for the waveforms and the spectrum, so the application should keep
 * passing in audio data.
 *
 * Takes effect at the next rendered frame. Switching between the two starts with new averages, so no
 * previous beat values are carried over. Can be called from any thread.
 *
 * @param instance The projectM instance handle.
 * @param enabled True to use the beat information from the application, false to use the audio data.
 * @since 4.2.0
 */
PROJECTM_EXPORT void projectm_set_external_beat_enabled(projectm_handle instance, bool enabled);

/**
 * @brief Returns whether beat values are calculated from beat information passed in by the application.
 * @param instance The projectM instance handle.
 * @return True if the beat information from the application is used, false if the audio data is used.
 * @since 4.2.0
 */
PROJECTM_EXPORT bool projectm_get_external_beat_enabled(projectm_handle instance);

/**
 * @brief Adds a beat at the next rendered frame.
 *
 * Use this function if the application knows when beats happen, e.g. from a beat tracker. Call it once
 * per beat, before rendering the frame the beat should appear in. Several beats before the same frame
 * are combined, using the highest strength in each band.
 *
 * Beats are ignored unless enabled with projectm_set_external_beat_enabled() first. Can be called from any
 * thread.
 *
 * @param instance The projectM instance handle.
 * @param bass The beat strength in the bass band, from 0.0 (no beat) to 1.0 (full beat).
 * @param mid The beat strength in the middle band, from 0.0 (no beat) to 1.0 (full beat).
 * @param treb The beat strength in the treble band, from 0.0 (no beat) to 1.0 (full beat).
 * @since 4.2.0
 */
PROJECTM_EXPORT void projectm_trigger_external_beat(projectm_handle instance, float bass, float mid, float treb);

/**
 * @brief Sets a tempo from which projectM calculates the beats itself.
 *
 * Use this function if the application knows the tempo and the beat position, e.g. from a tempo
 * synchronization protocol. projectM then adds a beat each time the beat phase reaches the next whole
 * beat, using the frame times. Call this function again to change the tempo or to correct the phase,
 * e.g. once per frame or whenever the tempo changes.
 *
 * Can be combined with projectm_trigger_external_beat(). Only has an effect if enabled with
 * projectm_set_external_beat_enabled(). Can be called from any thread.
 *
 * @param instance The projectM instance handle.
 * @param bpm The tempo in beats per minute. 0 stops the automatic beats.
 * @param beat_phase The position within the current beat at the next rendered frame, from 0.0 to 1.0.
 *                   0.0 means the next frame is on a beat. For Ableton Link, this is the fractional
 *                   part of the beat at the frame's output time.
 * @param bass The strength of the automatic beats in the bass band, from 0.0 to 1.0.
 * @param mid The strength of the automatic beats in the middle band, from 0.0 to 1.0.
 * @param treb The strength of the automatic beats in the treble band, from 0.0 to 1.0.
 * @since 4.2.0
 */
PROJECTM_EXPORT void projectm_set_external_beat_tempo(projectm_handle instance, double bpm, double beat_phase,
                                                      float bass, float mid, float treb);

#ifdef __cplusplus
} // extern "C"
#endif

