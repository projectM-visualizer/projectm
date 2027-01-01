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
#include "Renderer/TouchRenderer.hpp"

#include <Audio/AudioConstants.hpp>
#include <Renderer/BlendMode.hpp>
#include <Renderer/OpenGL.h>
#include <Renderer/ShaderCache.hpp>

#include <glm/vec4.hpp>

#include <algorithm>
#include <cmath>

namespace libprojectM {
namespace Renderer {

namespace {

#ifdef USE_GLES
constexpr char touchShaderVersion[] = "#version 300 es\n\n";
#else
constexpr char touchShaderVersion[] = "#version 330\n\n";
#endif

constexpr char touchVertexShader[] = R"(
precision mediump float;

layout(location = 0) in vec2 vertex_position;

void main() {
    gl_Position = vec4(vertex_position, 0.0, 1.0);
}
)";

constexpr char touchFragmentShader[] = R"(
precision mediump float;

uniform vec4 draw_color;

out vec4 color;

void main() {
    color = draw_color;
}
)";

// Audio::PCM scales samples to [-128, +128], whereas legacy libprojectM PCM used [-2, +2].
constexpr float legacyPcmScale = 1.0f / 64.0f;

constexpr float twoPi = 6.28318530718f;

} // namespace

TouchRenderer::TouchRenderer()
    : m_mesh(VertexBufferUsage::StreamDraw, false, false)
{
}

void TouchRenderer::AddTouch(int index, float x, float y, float size, float pressure)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_touchPoints.push_back(TouchPoint{index, x, y, size, pressure});
}

void TouchRenderer::Clear()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_touchPoints.clear();
}

auto TouchRenderer::HasTouches() const -> bool
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return !m_touchPoints.empty();
}

void TouchRenderer::GetTouchColor(int index, float& r, float& g, float& b)
{
    const int colorIndex = ((index % 12) + 12) % 12;
    switch (colorIndex)
    {
        case 0:
            r = 1.0f;
            g = 0.0f;
            b = 0.0f;
            break;
        case 1:
            r = 0.0f;
            g = 1.0f;
            b = 0.0f;
            break;
        case 2:
            r = 0.0f;
            g = 0.0f;
            b = 1.0f;
            break;
        case 3:
            r = 1.0f;
            g = 0.0f;
            b = 1.0f;
            break;
        case 4:
            r = 1.0f;
            g = 1.0f;
            b = 0.0f;
            break;
        case 5:
            r = 0.0f;
            g = 1.0f;
            b = 1.0f;
            break;
        case 6:
            r = 1.0f;
            g = 0.5f;
            b = 0.0f;
            break;
        case 7:
            r = 1.0f;
            g = 0.0f;
            b = 0.5f;
            break;
        case 8:
            r = 0.0f;
            g = 1.0f;
            b = 0.5f;
            break;
        case 9:
            r = 0.0f;
            g = 0.5f;
            b = 1.0f;
            break;
        case 10:
            r = 0.5f;
            g = 0.0f;
            b = 0.5f;
            break;
        case 11:
            r = 0.5f;
            g = 0.0f;
            b = 1.0f;
            break;
        default:
            r = 1.0f;
            g = 1.0f;
            b = 1.0f;
            break;
    }
}

auto TouchRenderer::BindShader(ShaderCache& shaderCache) -> std::shared_ptr<Shader>
{
    auto shader = m_shader.lock();
    if (!shader)
    {
        shader = shaderCache.Get("touch_waveform");
    }

    if (!shader)
    {
        std::string vertexSource(touchShaderVersion);
        std::string fragmentSource(touchShaderVersion);
        vertexSource.append(touchVertexShader);
        fragmentSource.append(touchFragmentShader);

        shader = std::make_shared<Shader>();
        shader->CompileProgram(vertexSource, fragmentSource);

        m_shader = shader;
        shaderCache.Insert("touch_waveform", shader);
    }

    shader->Bind();
    return shader;
}

void TouchRenderer::DrawLineMesh(std::vector<Point>& vertices,
                                 bool closeLoop,
                                 float desiredLineWidth,
                                 const RenderContext& renderContext)
{
    if (vertices.size() < 2)
    {
        return;
    }

#ifndef USE_GLES
    glDisable(GL_LINE_SMOOTH);
#endif

    GLfloat lineWidthRange[2] = {1.0f, 1.0f};
    glGetFloatv(GL_ALIASED_LINE_WIDTH_RANGE, lineWidthRange);

    const float clampedLineWidth = std::max(lineWidthRange[0], std::min(desiredLineWidth, lineWidthRange[1]));
    glLineWidth(clampedLineWidth);

    m_mesh.SetRenderPrimitiveType(Mesh::PrimitiveType::LineStrip);

    // If hardware caps glLineWidth below what was requested, draw 4 pixel-offset passes
    // (same technique as MilkdropPreset::Waveform thick lines).
    const int iterations = (desiredLineWidth > lineWidthRange[1] + 0.5f) ? 4 : 1;
    const float incrementX = 2.0f / static_cast<float>(renderContext.viewportSizeX);
    const float incrementY = 2.0f / static_cast<float>(renderContext.viewportSizeY);

    for (int iteration = 0; iteration < iterations; ++iteration)
    {
        switch (iteration)
        {
            case 0:
                break;
            case 1:
                for (auto& pt : vertices)
                {
                    pt.SetX(pt.X() + incrementX);
                }
                break;
            case 2:
                for (auto& pt : vertices)
                {
                    pt.SetY(pt.Y() + incrementY);
                }
                break;
            case 3:
                for (auto& pt : vertices)
                {
                    pt.SetX(pt.X() - incrementX);
                }
                break;
        }

        m_mesh.Vertices().Set(vertices);
        if (closeLoop)
        {
            // Drawn as a closed line strip: see VertexIndexArray::MakeLineLoopAsLineStrip().
            m_mesh.Indices().MakeLineLoopAsLineStrip(vertices.size());
        }
        else
        {
            m_mesh.Indices().Resize(vertices.size());
            m_mesh.Indices().MakeContinuous();
        }
        m_mesh.Update();
        m_mesh.Draw();
    }
}

void TouchRenderer::DrawSingleTouch(const TouchPoint& event,
                                    const Audio::FrameAudioData& audioData,
                                    const RenderContext& renderContext,
                                    const Shader& shader)
{
    float r = 1.0f;
    float g = 1.0f;
    float b = 1.0f;
    GetTouchColor(event.index, r, g, b);
    shader.SetUniformFloat4("draw_color", glm::vec4(r, g, b, 1.0f));

    // Legacy Renderer::DrawTouches() used scale = 20.0 * event.size.
    // Fall back to a sensible default if a touch device/emulator reports size == 0.
    const float effectiveSize = (event.size > 0.01f) ? event.size : 0.05f;
    const float scale = 20.0f * effectiveSize;
    const float fastScale = 0.5f * scale / (1.0f + audioData.vol * 3.0f);
    const float aspect = static_cast<float>(renderContext.viewportSizeY) /
                         static_cast<float>(renderContext.viewportSizeX);

    constexpr int delayOffset = 32;
    constexpr int sampleCount = Audio::WaveformSamples - delayOffset;

    float maxAbsSample = 0.0f;
    for (int i = 0; i < sampleCount; ++i)
    {
        maxAbsSample = std::max(maxAbsSample, std::fabs(audioData.waveformRight[i]));
        maxAbsSample = std::max(maxAbsSample, std::fabs(audioData.waveformLeft[i + delayOffset]));
    }

    const float desiredLineWidth = (renderContext.viewportSizeX < 512)
                                       ? 1.0f
                                       : static_cast<float>(renderContext.viewportSizeX) / 512.0f;

    std::vector<Point> vertices;
    if (maxAbsSample > 1e-4f)
    {
        // Legacy MilkdropWaveform BlobTouch mode: Lissajous figure from R[i] and L[i + 32].
        vertices.resize(sampleCount);
        for (int i = 0; i < sampleCount; ++i)
        {
            const float pcmR = audioData.waveformRight[i] * legacyPcmScale;
            const float pcmL = audioData.waveformLeft[i + delayOffset] * legacyPcmScale;

            const float wx = pcmR * fastScale * aspect + event.x;
            const float wy = pcmL * fastScale + event.y;

            vertices[i] = {wx * 2.0f - 1.0f, wy * 2.0f - 1.0f};
        }

        DrawLineMesh(vertices, false, desiredLineWidth, renderContext);
    }
    else
    {
        // When audio input is completely silent, draw a small ring at the touch point
        // so single-finger drawing remains visible.
        constexpr int ringSegments = 48;
        const float radius = std::min(0.08f, std::max(0.015f, 0.025f * fastScale));
        vertices.resize(ringSegments);
        for (int i = 0; i < ringSegments; ++i)
        {
            const float theta = (static_cast<float>(i) / static_cast<float>(ringSegments)) * twoPi;
            const float wx = std::cos(theta) * radius * aspect + event.x;
            const float wy = std::sin(theta) * radius + event.y;
            vertices[i] = {wx * 2.0f - 1.0f, wy * 2.0f - 1.0f};
        }

        DrawLineMesh(vertices, true, desiredLineWidth, renderContext);
    }
}

void TouchRenderer::DrawMultiTouch(const std::vector<TouchPoint>& points,
                                   const Audio::FrameAudioData& audioData,
                                   const RenderContext& renderContext,
                                   const Shader& shader)
{
    constexpr int sampleCount = Audio::WaveformSamples;
    const float mult = 1.0f / (1.0f + audioData.vol * 3.0f);
    const float desiredLineWidth = (renderContext.viewportSizeX < 512)
                                       ? 1.0f
                                       : static_cast<float>(renderContext.viewportSizeX) / 256.0f;

    const size_t count = points.size();
    const size_t numWaves = (count == 2) ? 1 : count;

    std::vector<Point> vertices(sampleCount);

    for (size_t i = 0; i < numWaves; ++i)
    {
        const TouchPoint& p1 = points[i];
        const TouchPoint& p2 = points[(i + 1) % count];

        float r = 1.0f;
        float g = 1.0f;
        float b = 1.0f;
        GetTouchColor(p1.index, r, g, b);
        shader.SetUniformFloat4("draw_color", glm::vec4(r, g, b, 1.0f));

        const float xdelta = (p2.x - p1.x) / static_cast<float>(sampleCount - 1);
        const float ydelta = (p2.y - p1.y) / static_cast<float>(sampleCount - 1);

        const float angle = std::atan2(ydelta, xdelta);
        const float xcomponent = std::sin(angle);
        const float ycomponent = -std::cos(angle);

        for (int s = 0; s < sampleCount; ++s)
        {
            const float value = (audioData.waveformLeft[s] * legacyPcmScale) * mult;
            const float px = p1.x + static_cast<float>(s) * xdelta + xcomponent * value;
            const float py = p1.y + static_cast<float>(s) * ydelta + ycomponent * value;

            vertices[s] = {px * 2.0f - 1.0f, py * 2.0f - 1.0f};
        }

        DrawLineMesh(vertices, false, desiredLineWidth, renderContext);
    }
}

void TouchRenderer::Draw(const Audio::FrameAudioData& audioData, const RenderContext& renderContext)
{
    if (renderContext.viewportSizeX <= 0 || renderContext.viewportSizeY <= 0 || renderContext.shaderCache == nullptr)
    {
        return;
    }

    std::vector<TouchPoint> points;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_touchPoints.empty())
        {
            return;
        }
        points = m_touchPoints;
    }

    BlendMode::Set(true, BlendMode::Function::SourceAlpha, BlendMode::Function::OneMinusSourceAlpha);

    auto shader = BindShader(*renderContext.shaderCache);

    if (points.size() == 1)
    {
        DrawSingleTouch(points[0], audioData, renderContext, *shader);
    }
    else
    {
        DrawMultiTouch(points, audioData, renderContext, *shader);
    }

    glLineWidth(1.0f);
    Mesh::Unbind();
    Shader::Unbind();
    BlendMode::SetBlendActive(false);
}

} // namespace Renderer
} // namespace libprojectM
