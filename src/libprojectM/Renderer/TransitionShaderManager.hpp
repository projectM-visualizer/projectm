#pragma once

#include "Renderer/Shader.hpp"

#include <cstdint>
#include <random>
#include <vector>

namespace libprojectM {
namespace Renderer {

/**
 * @brief Manages all available transition shaders.
 */
class TransitionShaderManager
{
public:
    enum TransitionFlag : uint32_t
    {
        kTransitionCircle = 1u << 0u,
        kTransitionPlasma = 1u << 1u,
        kTransitionSimpleBlend = 1u << 2u,
        kTransitionSweep = 1u << 3u,
        kTransitionWarp = 1u << 4u,
        kTransitionZoomBlur = 1u << 5u,
        kTransitionAll = (1u << 6u) - 1u
    };

    TransitionShaderManager();

    /**
     * @brief Selects a random transition shader from the currently enabled list.
     * @return A shared pointer to a transition shader.
     */
    auto RandomTransition() -> std::shared_ptr<Shader>;

    /**
     * @brief Sets the bitmask of enabled transition types.
     * @param transitionMask Bitmask of TransitionFlag values. If no valid bit is set, defaults to kTransitionSimpleBlend.
     */
    void SetEnabledTransitions(uint32_t transitionMask);

    /**
     * @brief Returns the bitmask of currently enabled transition types.
     * @return Bitmask of TransitionFlag values.
     */
    auto EnabledTransitions() const -> uint32_t;

    /**
     * @brief Masks a transition bitmask to known flags, falling back to kTransitionSimpleBlend if empty.
     * @param transitionMask Input bitmask of TransitionFlag values.
     * @return Sanitized non-zero bitmask of known TransitionFlag values.
     */
    static auto SanitizeTransitionMask(uint32_t transitionMask) -> uint32_t;

private:
    struct TransitionEntry
    {
        uint32_t flag;
        std::shared_ptr<Shader> shader;
    };

    /**
     * @brief Compiles a single transition shader program.
     * @param shaderBodyCode The mainImage() fragment shader code, without any headers etc.
     */
    static auto CompileTransitionShader(const std::string& shaderBodyCode) -> std::shared_ptr<Shader>;

    std::vector<TransitionEntry> m_transitionShaders; //!< Currently loaded and compiled transition shaders.
    uint32_t m_enabledTransitions{kTransitionAll};    //!< Bitmask of enabled transition types.

    std::random_device m_randomDevice; //!< Seed for the random number generator
    std::mt19937 m_mersenneTwister;    //!< Random engine to select shader
};

} // namespace Renderer
} // namespace libprojectM
