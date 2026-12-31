#include "PlaylistCWrapper.hpp"
#include "ProjectMAPIMocks.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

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

namespace {

void AddPresets(PlaylistCWrapper& playlist, std::initializer_list<const char*> names)
{
    for (auto name : names)
    {
        ASSERT_TRUE(playlist.AddItem(name, Playlist::InsertAtEnd, false));
    }
}

auto Handle(PlaylistCWrapper& playlist) -> projectm_playlist_handle
{
    return reinterpret_cast<projectm_playlist_handle>(&playlist);
}

auto HistoryNames(const PlaylistCWrapper& playlist) -> std::vector<std::string>
{
    std::vector<std::string> names;
    for (auto index : playlist.HistoryItems())
    {
        if (index < playlist.Size())
        {
            names.push_back(playlist.Items().at(index).Filename());
        }
        else
        {
            names.push_back("<out of range>");
        }
    }
    return names;
}

auto CurrentName(const PlaylistCWrapper& playlist) -> std::string
{
    return playlist.Items().at(playlist.PresetIndex()).Filename();
}

} // namespace


TEST_F(FailedPresetRetry, ConsecutiveForwardFailuresKeepPreviousHistory)
{
    PlaylistCWrapper playlist(DummyInstance());
    AddPresets(playlist, {"x", "y", "a", "broken-b", "broken-c", "d"});
    auto handle = Handle(playlist);

    projectm_playlist_set_position(handle, 0, true);
    projectm_playlist_play_next(handle, true);
    projectm_playlist_play_next(handle, true);
    ASSERT_EQ(CurrentName(playlist), "a");

    projectm_playlist_play_next(handle, true);

    EXPECT_EQ(CurrentName(playlist), "d");
    EXPECT_EQ(playlist.Size(), 4u);
    EXPECT_EQ(HistoryNames(playlist), (std::vector<std::string>{"x", "y", "a"}));

    projectm_playlist_play_last(handle, true);
    EXPECT_EQ(CurrentName(playlist), "a");
    EXPECT_EQ(HistoryNames(playlist), (std::vector<std::string>{"x", "y"}));
}


TEST_F(FailedPresetRetry, InitialFailedPresetIsNotKeptInHistory)
{
    PlaylistCWrapper playlist(DummyInstance());
    AddPresets(playlist, {"broken-a", "broken-b", "c", "d"});
    auto handle = Handle(playlist);

    projectm_playlist_set_position(handle, 0, true);

    EXPECT_EQ(CurrentName(playlist), "c");
    EXPECT_TRUE(playlist.HistoryItems().empty());
}


TEST_F(FailedPresetRetry, FailedCurrentPresetIsRemovedFromEarlierHistory)
{
    PlaylistCWrapper playlist(DummyInstance());
    AddPresets(playlist, {"x", "y", "broken-a", "broken-b", "c"});
    auto handle = Handle(playlist);

    projectm_playlist_set_position(handle, 1, true); // y
    projectm_playlist_set_position(handle, 0, true); // x
    ASSERT_EQ(HistoryNames(playlist), (std::vector<std::string>{"x", "y"}));

    // Make the currently playing preset fail when it is selected again.
    projectm_test_set_load_failure_predicate(+[](const char* filename) {
        return FilenameIsBroken(filename) || std::strcmp(filename, "x") == 0;
    });
    projectm_playlist_set_position(handle, 0, true);

    EXPECT_EQ(CurrentName(playlist), "y");
    EXPECT_EQ(HistoryNames(playlist), (std::vector<std::string>{"y"}));
    ExpectHistoryInRange(playlist);
}


TEST_F(FailedPresetRetry, ForwardFailuresWithoutPreviousHistory)
{
    PlaylistCWrapper playlist(DummyInstance());
    AddPresets(playlist, {"a", "broken-b", "broken-c", "d"});
    auto handle = Handle(playlist);
    ASSERT_TRUE(playlist.HistoryItems().empty());

    projectm_playlist_play_next(handle, true);

    EXPECT_EQ(CurrentName(playlist), "d");
    EXPECT_EQ(HistoryNames(playlist), (std::vector<std::string>{"a"}));

    projectm_playlist_play_last(handle, true);
    EXPECT_EQ(CurrentName(playlist), "a");
    EXPECT_TRUE(playlist.HistoryItems().empty());
}


TEST_F(FailedPresetRetry, HistorySurvivesFailedLastPresetsAndWrap)
{
    PlaylistCWrapper playlist(DummyInstance());
    AddPresets(playlist, {"broken-first", "x", "y", "a", "broken-last"});
    auto handle = Handle(playlist);

    projectm_playlist_set_position(handle, 1, true);
    projectm_playlist_play_next(handle, true);
    projectm_playlist_play_next(handle, true);
    ASSERT_EQ(CurrentName(playlist), "a");

    projectm_playlist_play_next(handle, true);

    EXPECT_EQ(CurrentName(playlist), "x");
    EXPECT_EQ(playlist.Size(), 3u);
    EXPECT_EQ(HistoryNames(playlist), (std::vector<std::string>{"x", "y", "a"}));
    ExpectHistoryInRange(playlist);

    projectm_playlist_play_last(handle, true);
    EXPECT_EQ(CurrentName(playlist), "a");
}


TEST_F(FailedPresetRetry, AllPresetsFailingLeaveEmptyHistory)
{
    PlaylistCWrapper playlist(DummyInstance());
    AddPresets(playlist, {"broken-a", "broken-b", "broken-c"});

    projectm_playlist_set_position(Handle(playlist), 0, true);

    EXPECT_TRUE(playlist.Empty());
    EXPECT_TRUE(playlist.HistoryItems().empty());
}


TEST_F(FailedPresetRetry, ForwardFailureKeepsHistoryWhenRetriesStop)
{
    PlaylistCWrapper playlist(DummyInstance());
    playlist.SetRetryCount(2);
    AddPresets(playlist, {"x", "a", "broken-b", "broken-c", "d"});
    auto handle = Handle(playlist);

    projectm_playlist_set_position(handle, 0, true);
    projectm_playlist_play_next(handle, true);
    projectm_playlist_play_next(handle, true);

    EXPECT_EQ(CurrentName(playlist), "broken-c");
    EXPECT_EQ(HistoryNames(playlist), (std::vector<std::string>{"x", "a"}));
}


TEST_F(FailedPresetRetry, HistoryAndShuffleFailuresKeepExistingHistoryBehavior)
{
    PlaylistCWrapper playlist(DummyInstance());
    AddPresets(playlist, {"x", "y", "a"});
    auto handle = Handle(playlist);

    projectm_playlist_set_position(handle, 1, true); // y
    projectm_playlist_set_position(handle, 2, true); // a
    projectm_playlist_set_position(handle, 0, true); // x
    ASSERT_EQ(HistoryNames(playlist), (std::vector<std::string>{"x", "y", "a"}));

    playlist.SetLastNavigationDirection(PlaylistCWrapper::NavigationDirection::Last);
    PlaylistCWrapper::OnPresetSwitchFailed("x", "load failed", &playlist);
    EXPECT_EQ(HistoryNames(playlist), (std::vector<std::string>{"x", "y", "a"}));

    playlist.SetLastNavigationDirection(PlaylistCWrapper::NavigationDirection::Previous);
    PlaylistCWrapper::OnPresetSwitchFailed("x", "load failed", &playlist);
    EXPECT_EQ(HistoryNames(playlist), (std::vector<std::string>{"x", "y"}));

    playlist.SetShuffle(true);
    playlist.SetLastNavigationDirection(PlaylistCWrapper::NavigationDirection::Next);
    PlaylistCWrapper::OnPresetSwitchFailed("x", "load failed", &playlist);
    EXPECT_EQ(HistoryNames(playlist), (std::vector<std::string>{"x"}));
}
