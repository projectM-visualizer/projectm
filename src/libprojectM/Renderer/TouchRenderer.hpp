/**
 * projectM -- Milkdrop-esque visualisation SDK
 * Copyright (C)2003-2026 projectM Team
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

#include <Audio/FrameAudioData.hpp>
#include <Renderer/Mesh.hpp>
#include <Renderer/RenderContext.hpp>
#include <Renderer/Shader.hpp>

#include <memory>
#include <mutex>
#include <vector>

namespace libprojectM {
namespace Renderer {

struct TouchPoint
{
    int index{0};
    float x{0.0f};
    float y{0.0f};
    float size{0.0f};
    float pressure{0.0f};
};

/**
 * @brief Renders interactive single-finger and multi-finger audio-reactive waveforms
 *        into the active preset framebuffer so they participate in warp and feedback effects.
 */
class TouchRenderer
{
public:
    TouchRenderer();

    void AddTouch(int index, float x, float y, float size, float pressure);

    void Clear();

    auto HasTouches() const -> bool;

    void Draw(const Audio::FrameAudioData& audioData, const RenderContext& renderContext);

private:
    static void GetTouchColor(int index, float& r, float& g, float& b);

    auto BindShader(ShaderCache& shaderCache) -> std::shared_ptr<Shader>;

    void DrawLineMesh(std::vector<Point>& vertices,
                      Mesh::PrimitiveType primitiveType,
                      float desiredLineWidth,
                      const RenderContext& renderContext);

    void DrawSingleTouch(const TouchPoint& event,
                         const Audio::FrameAudioData& audioData,
                         const RenderContext& renderContext,
                         const Shader& shader);

    void DrawMultiTouch(const std::vector<TouchPoint>& points,
                        const Audio::FrameAudioData& audioData,
                        const RenderContext& renderContext,
                        const Shader& shader);

    mutable std::mutex m_mutex;
    std::vector<TouchPoint> m_touchPoints;

    Mesh m_mesh;
    std::weak_ptr<Shader> m_shader;
};

} // namespace Renderer
} // namespace libprojectM
