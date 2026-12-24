#include <gtest/gtest.h>

#include <Renderer/TransitionShaderManager.hpp>
#include <projectM-4/types.h>

using libprojectM::Renderer::TransitionShaderManager;

TEST(TransitionShaderManager, CFlagsMatchInternalFlags)
{
    EXPECT_EQ(static_cast<uint32_t>(PROJECTM_TRANSITION_CIRCLE), TransitionShaderManager::kTransitionCircle);
    EXPECT_EQ(static_cast<uint32_t>(PROJECTM_TRANSITION_PLASMA), TransitionShaderManager::kTransitionPlasma);
    EXPECT_EQ(static_cast<uint32_t>(PROJECTM_TRANSITION_SIMPLE_BLEND), TransitionShaderManager::kTransitionSimpleBlend);
    EXPECT_EQ(static_cast<uint32_t>(PROJECTM_TRANSITION_SWEEP), TransitionShaderManager::kTransitionSweep);
    EXPECT_EQ(static_cast<uint32_t>(PROJECTM_TRANSITION_WARP), TransitionShaderManager::kTransitionWarp);
    EXPECT_EQ(static_cast<uint32_t>(PROJECTM_TRANSITION_ZOOM_BLUR), TransitionShaderManager::kTransitionZoomBlur);
    EXPECT_EQ(static_cast<uint32_t>(PROJECTM_TRANSITION_ALL), TransitionShaderManager::kTransitionAll);
}

TEST(TransitionShaderManager, SanitizeTransitionMask)
{
    // All known bits preserved
    EXPECT_EQ(TransitionShaderManager::SanitizeTransitionMask(PROJECTM_TRANSITION_ALL),
              static_cast<uint32_t>(PROJECTM_TRANSITION_ALL));

    // Individual and combined flags preserved
    EXPECT_EQ(TransitionShaderManager::SanitizeTransitionMask(PROJECTM_TRANSITION_SIMPLE_BLEND),
              static_cast<uint32_t>(PROJECTM_TRANSITION_SIMPLE_BLEND));
    const uint32_t subset = PROJECTM_TRANSITION_CIRCLE | PROJECTM_TRANSITION_WARP;
    EXPECT_EQ(TransitionShaderManager::SanitizeTransitionMask(subset), subset);

    // Unknown high bits stripped
    EXPECT_EQ(TransitionShaderManager::SanitizeTransitionMask(subset | 0xFFFF0000u), subset);

    // Empty or unknown-only masks fall back to simple blend
    EXPECT_EQ(TransitionShaderManager::SanitizeTransitionMask(0u),
              static_cast<uint32_t>(PROJECTM_TRANSITION_SIMPLE_BLEND));
    EXPECT_EQ(TransitionShaderManager::SanitizeTransitionMask(0xFFFF0000u),
              static_cast<uint32_t>(PROJECTM_TRANSITION_SIMPLE_BLEND));
}
