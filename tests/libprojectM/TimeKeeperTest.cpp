#include <gtest/gtest.h>

#include <TimeKeeper.hpp>

using libprojectM::TimeKeeper;

TEST(TimeKeeper, SmoothRatioWithoutSoftCutDuration)
{
    TimeKeeper timeKeeper(10.0, 0.0, 60.0, 0.0);
    timeKeeper.SetFrameTime(10.0);
    timeKeeper.UpdateTimers();

    // The preset switch callback runs after updating the timers, so the ratio is first
    // checked at the same time the transition was started.
    timeKeeper.StartSmoothing();

    EXPECT_DOUBLE_EQ(timeKeeper.SmoothRatio(), 1.0);
}

TEST(TimeKeeper, SmoothRatio)
{
    TimeKeeper timeKeeper(10.0, 4.0, 60.0, 0.0);
    timeKeeper.SetFrameTime(10.0);
    timeKeeper.UpdateTimers();
    timeKeeper.StartSmoothing();

    EXPECT_DOUBLE_EQ(timeKeeper.SmoothRatio(), 0.0);

    timeKeeper.SetFrameTime(13.0);
    timeKeeper.UpdateTimers();

    EXPECT_DOUBLE_EQ(timeKeeper.SmoothRatio(), 0.75);
}
