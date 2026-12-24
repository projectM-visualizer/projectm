#include "Renderer/TransitionShaderManager.hpp"

#include "BuiltInTransitionsResources.hpp"

namespace libprojectM {
namespace Renderer {

TransitionShaderManager::TransitionShaderManager()
    : m_transitionShaders({{kTransitionCircle, CompileTransitionShader(kTransitionShaderBuiltInCircleGlsl330)},
                           {kTransitionPlasma, CompileTransitionShader(kTransitionShaderBuiltInPlasmaGlsl330)},
                           {kTransitionSimpleBlend, CompileTransitionShader(kTransitionShaderBuiltInSimpleBlendGlsl330)},
                           {kTransitionSweep, CompileTransitionShader(kTransitionShaderBuiltInSweepGlsl330)},
                           {kTransitionWarp, CompileTransitionShader(kTransitionShaderBuiltInWarpGlsl330)},
                           {kTransitionZoomBlur, CompileTransitionShader(kTransitionShaderBuiltInZoomBlurGlsl330)}})
    , m_mersenneTwister(m_randomDevice())
{
}

auto TransitionShaderManager::RandomTransition() -> std::shared_ptr<Shader>
{
    if (m_transitionShaders.empty())
    {
        return {};
    }

    std::vector<std::shared_ptr<Shader>> enabledShaders;
    enabledShaders.reserve(m_transitionShaders.size());
    for (const auto& entry : m_transitionShaders)
    {
        if ((entry.flag & m_enabledTransitions) != 0 && entry.shader != nullptr)
        {
            enabledShaders.push_back(entry.shader);
        }
    }

    if (!enabledShaders.empty())
    {
        return enabledShaders.at(m_mersenneTwister() % enabledShaders.size());
    }

    // Fallback to simple blend if compiled, otherwise any compiled shader.
    for (const auto& entry : m_transitionShaders)
    {
        if (entry.flag == kTransitionSimpleBlend && entry.shader != nullptr)
        {
            return entry.shader;
        }
    }
    for (const auto& entry : m_transitionShaders)
    {
        if (entry.shader != nullptr)
        {
            return entry.shader;
        }
    }

    return {};
}

void TransitionShaderManager::SetEnabledTransitions(uint32_t transitionMask)
{
    m_enabledTransitions = SanitizeTransitionMask(transitionMask);
}

auto TransitionShaderManager::EnabledTransitions() const -> uint32_t
{
    return m_enabledTransitions;
}

auto TransitionShaderManager::SanitizeTransitionMask(uint32_t transitionMask) -> uint32_t
{
    const uint32_t sanitized = transitionMask & kTransitionAll;
    return sanitized != 0 ? sanitized : static_cast<uint32_t>(kTransitionSimpleBlend);
}

auto TransitionShaderManager::CompileTransitionShader(const std::string& shaderBodyCode) -> std::shared_ptr<Shader>
{
    std::string fragmentShaderSource(Shader::VersionHeaderWithDefaultPrecision());
    fragmentShaderSource.append(kTransitionShaderHeaderGlsl330);
    fragmentShaderSource.append("\n");
    fragmentShaderSource.append(shaderBodyCode);
    fragmentShaderSource.append("\n");
    fragmentShaderSource.append(kTransitionShaderMainGlsl330);

    try
    {
        auto transitionShader = std::make_shared<Shader>();
        transitionShader->CompileProgram(Shader::VersionHeaderWithDefaultPrecision() + kTransitionVertexShaderGlsl330, fragmentShaderSource);
        return transitionShader;
    }
    catch (const ShaderException&)
    {
        // ToDo: Log proper shader compile error once logging API is in place
        return {};
    }
}

} // namespace Renderer
} // namespace libprojectM
