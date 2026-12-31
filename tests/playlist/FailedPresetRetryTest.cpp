#include "PlaylistCWrapper.hpp"
#include "ProjectMAPIMocks.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>

using libprojectM::Playlist::Playlist;
using libprojectM::Playlist::PlaylistCWrapper;

namespace {

bool FilenameIsBroken(const char* filename)
{
    return filename != nullptr && std::strstr(filename, "broken") != nullptr;
}

auto DummyInstance() -> projectm_handle
{
    return reinterpret_cast<projectm_handle>(static_cast<uintptr_t>(1));
}

class FailedPresetRetry : public testing::Test
{
protected:
    void SetUp() override
    {
        projectm_test_set_load_failure_predicate(&FilenameIsBroken);
        projectm_test_clear_loaded_presets();
    }

    void TearDown() override
    {
        projectm_test_set_load_failure_predicate(nullptr);
        projectm_test_clear_loaded_presets();
    }
};

void ExpectHistoryInRange(const PlaylistCWrapper& playlist)
{
    for (auto historyIndex : playlist.HistoryItems())
    {
        EXPECT_LT(historyIndex, playlist.Size());
    }
}

} // namespace

// A broken preset is deleted before the retry. The preset that was after it has
// already moved into that index, so stepping forward again skips it.
TEST_F(FailedPresetRetry, ForwardRetryDoesNotSkipTheFollowingPreset)
{
    PlaylistCWrapper playlist(DummyInstance());
    playlist.SetRetryCount(5);
    ASSERT_TRUE(playlist.AddItem("/presets/a.milk", Playlist::InsertAtEnd, false));
    ASSERT_TRUE(playlist.AddItem("/presets/broken-b.milk", Playlist::InsertAtEnd, false));
    ASSERT_TRUE(playlist.AddItem("/presets/c.milk", Playlist::InsertAtEnd, false));
    ASSERT_TRUE(playlist.AddItem("/presets/d.milk", Playlist::InsertAtEnd, false));

    playlist.SetLastNavigationDirection(PlaylistCWrapper::NavigationDirection::Next);
    const auto failedIndex = playlist.NextPresetIndex();
    ASSERT_EQ(failedIndex, 1u);

    playlist.PlayPresetIndex(failedIndex, true);

    const auto& loaded = projectm_test_loaded_presets();
    ASSERT_EQ(loaded.size(), 2u);
    EXPECT_EQ(loaded.at(0), "/presets/broken-b.milk");
    EXPECT_EQ(loaded.at(1), "/presets/c.milk");

    ASSERT_EQ(playlist.Size(), 3u);
    EXPECT_EQ(playlist.Items().at(0).Filename(), "/presets/a.milk");
    EXPECT_EQ(playlist.Items().at(1).Filename(), "/presets/c.milk");
    EXPECT_EQ(playlist.Items().at(2).Filename(), "/presets/d.milk");
    EXPECT_EQ(playlist.PresetIndex(), 1u);
    ExpectHistoryInRange(playlist);
}

TEST_F(FailedPresetRetry, ConsecutiveForwardFailuresDoNotSkipAGoodPreset)
{
    PlaylistCWrapper playlist(DummyInstance());
    playlist.SetRetryCount(5);
    ASSERT_TRUE(playlist.AddItem("/presets/a.milk", Playlist::InsertAtEnd, false));
    ASSERT_TRUE(playlist.AddItem("/presets/broken-b.milk", Playlist::InsertAtEnd, false));
    ASSERT_TRUE(playlist.AddItem("/presets/broken-c.milk", Playlist::InsertAtEnd, false));
    ASSERT_TRUE(playlist.AddItem("/presets/d.milk", Playlist::InsertAtEnd, false));

    playlist.SetLastNavigationDirection(PlaylistCWrapper::NavigationDirection::Next);
    playlist.PlayPresetIndex(playlist.NextPresetIndex(), true);

    const auto& loaded = projectm_test_loaded_presets();
    ASSERT_EQ(loaded.size(), 3u);
    EXPECT_EQ(loaded.at(0), "/presets/broken-b.milk");
    EXPECT_EQ(loaded.at(1), "/presets/broken-c.milk");
    EXPECT_EQ(loaded.at(2), "/presets/d.milk");

    ASSERT_EQ(playlist.Size(), 2u);
    EXPECT_EQ(playlist.Items().at(0).Filename(), "/presets/a.milk");
    EXPECT_EQ(playlist.Items().at(1).Filename(), "/presets/d.milk");
    EXPECT_EQ(playlist.PresetIndex(), 1u);
    ExpectHistoryInRange(playlist);
}

TEST_F(FailedPresetRetry, ForwardRetryWrapsAfterTheLastPreset)
{
    PlaylistCWrapper playlist(DummyInstance());
    playlist.SetRetryCount(5);
    ASSERT_TRUE(playlist.AddItem("/presets/a.milk", Playlist::InsertAtEnd, false));
    ASSERT_TRUE(playlist.AddItem("/presets/broken-b.milk", Playlist::InsertAtEnd, false));

    playlist.SetLastNavigationDirection(PlaylistCWrapper::NavigationDirection::Next);
    const auto failedIndex = playlist.NextPresetIndex();
    ASSERT_EQ(failedIndex, 1u);

    playlist.PlayPresetIndex(failedIndex, true);

    const auto& loaded = projectm_test_loaded_presets();
    ASSERT_EQ(loaded.size(), 2u);
    EXPECT_EQ(loaded.at(0), "/presets/broken-b.milk");
    EXPECT_EQ(loaded.at(1), "/presets/a.milk");
    ASSERT_EQ(playlist.Size(), 1u);
    EXPECT_EQ(playlist.PresetIndex(), 0u);
    EXPECT_EQ(playlist.Items().at(0).Filename(), "/presets/a.milk");
    ExpectHistoryInRange(playlist);
}

TEST_F(FailedPresetRetry, BackwardRetryStillMovesToThePreviousPreset)
{
    PlaylistCWrapper playlist(DummyInstance());
    playlist.SetRetryCount(5);
    ASSERT_TRUE(playlist.AddItem("/presets/a.milk", Playlist::InsertAtEnd, false));
    ASSERT_TRUE(playlist.AddItem("/presets/broken-b.milk", Playlist::InsertAtEnd, false));
    ASSERT_TRUE(playlist.AddItem("/presets/c.milk", Playlist::InsertAtEnd, false));

    ASSERT_EQ(playlist.SetPresetIndex(2), 2u);
    projectm_test_clear_loaded_presets();

    playlist.SetLastNavigationDirection(PlaylistCWrapper::NavigationDirection::Previous);
    const auto failedIndex = playlist.PreviousPresetIndex();
    ASSERT_EQ(failedIndex, 1u);

    playlist.PlayPresetIndex(failedIndex, true);

    const auto& loaded = projectm_test_loaded_presets();
    ASSERT_EQ(loaded.size(), 2u);
    EXPECT_EQ(loaded.at(0), "/presets/broken-b.milk");
    EXPECT_EQ(loaded.at(1), "/presets/a.milk");
    EXPECT_EQ(playlist.PresetIndex(), 0u);
    ASSERT_EQ(playlist.Size(), 2u);
    EXPECT_EQ(playlist.Items().at(0).Filename(), "/presets/a.milk");
    EXPECT_EQ(playlist.Items().at(1).Filename(), "/presets/c.milk");
    ExpectHistoryInRange(playlist);
}
