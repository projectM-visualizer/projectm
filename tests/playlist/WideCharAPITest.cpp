/**
 * Tests for the narrow ("A") and wide-character ("W") variants of the playlist API.
 *
 * Narrow strings must be passed through unchanged, wide strings are kept as wide strings and
 * passed to the wide-character projectM functions.
 */
#include "ProjectMAPIMocks.h"

#include <api/projectM-4/playlist.h>

#include <libprojectM/FilePath.hpp>

#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

using libprojectM::FilePath;

namespace {

// "B_<U+26A0>_Warning.milk" - U+26A0 isn't part of any ANSI code page.
const std::wstring WarningFile{L"B_\u26A0_Warning.milk"};

const std::wstring UnicodeDataDir{FilePath::NarrowToWide(PROJECTM_PLAYLIST_TEST_DATA_DIR "/presets-unicode")};

/**
 * @brief Owns a playlist instance created with the C API.
 */
class PlaylistHandle
{
public:
    PlaylistHandle()
        : m_handle(projectm_playlist_create(nullptr))
    {
        g_lastLoadedPresetFile.clear();
        g_lastLoadedPresetFileW.clear();
    }

    ~PlaylistHandle()
    {
        projectm_playlist_destroy(m_handle);
    }

    operator projectm_playlist_handle() const
    {
        return m_handle;
    }

private:
    projectm_playlist_handle m_handle;
};

auto FileNameOnly(const std::wstring& path) -> std::wstring
{
    return path.substr(path.find_last_of(L"/\\") + 1);
}

auto ItemsW(projectm_playlist_handle playlist) -> std::vector<std::wstring>
{
    std::vector<std::wstring> result;

    auto* items = projectm_playlist_itemsW(playlist, 0, projectm_playlist_size(playlist));
    for (size_t index = 0; items[index] != nullptr; index++)
    {
        result.emplace_back(items[index]);
    }
    projectm_playlist_free_string_arrayW(items);

    return result;
}

} // namespace


TEST(projectMPlaylistWideAPI, AddPathWAddsAllFilesWithWideNames)
{
    for (bool recursive : {false, true})
    {
        PlaylistHandle playlist;

        EXPECT_EQ(projectm_playlist_add_pathW(playlist, UnicodeDataDir.c_str(), recursive, false), 3);

        auto items = ItemsW(playlist);
        ASSERT_EQ(items.size(), 3);

        std::vector<std::wstring> names;
        for (const auto& item : items)
        {
            // The full path keeps the directory as given.
            EXPECT_EQ(item.compare(0, UnicodeDataDir.length(), UnicodeDataDir), 0);
            names.push_back(FileNameOnly(item));
        }
        std::sort(names.begin(), names.end());

        EXPECT_EQ(names.at(0), L"A_Before.milk");
        EXPECT_EQ(names.at(1), WarningFile);
        EXPECT_EQ(names.at(2), L"C_After.milk");
    }
}


TEST(projectMPlaylistWideAPI, InsertPathW)
{
    PlaylistHandle playlist;

    ASSERT_TRUE(projectm_playlist_add_presetW(playlist, L"/first.milk", false));
    ASSERT_TRUE(projectm_playlist_add_presetW(playlist, L"/last.milk", false));

    EXPECT_EQ(projectm_playlist_insert_pathW(playlist, UnicodeDataDir.c_str(), 1, false, false), 3);

    auto items = ItemsW(playlist);
    ASSERT_EQ(items.size(), 5);
    EXPECT_EQ(items.front(), L"/first.milk");
    EXPECT_EQ(items.back(), L"/last.milk");
}


TEST(projectMPlaylistWideAPI, AddPathWMissingDirectory)
{
    PlaylistHandle playlist;

    const std::wstring missingDir{UnicodeDataDir + L"/missing_\u26A0"};
    for (bool recursive : {false, true})
    {
        uint32_t presetsAdded{1};
        EXPECT_NO_THROW(presetsAdded = projectm_playlist_add_pathW(playlist, missingDir.c_str(), recursive, false));
        EXPECT_EQ(presetsAdded, 0);

        presetsAdded = 1;
        EXPECT_NO_THROW(presetsAdded = projectm_playlist_insert_pathW(playlist, missingDir.c_str(), 0, recursive, false));
        EXPECT_EQ(presetsAdded, 0);
    }
    EXPECT_EQ(projectm_playlist_size(playlist), 0);
}


TEST(projectMPlaylistWideAPI, NarrowStringsArePassedThroughUnchanged)
{
    PlaylistHandle playlist;

    // Not valid UTF-8, and not necessarily valid in the active code page either.
    const std::string bytes{"/presets/\xFF\xFE\x80.milk"};

    ASSERT_TRUE(projectm_playlist_add_preset(playlist, bytes.c_str(), false));

    auto* item = projectm_playlist_item(playlist, 0);
    ASSERT_NE(item, nullptr);
    EXPECT_EQ(std::string(item), bytes);
    projectm_playlist_free_string(item);

    auto* items = projectm_playlist_items(playlist, 0, 1);
    ASSERT_NE(items[0], nullptr);
    EXPECT_EQ(std::string(items[0]), bytes);
    EXPECT_EQ(items[1], nullptr);
    projectm_playlist_free_string_array(items);

    projectm_playlist_set_position(playlist, 0, true);
    EXPECT_EQ(g_lastLoadedPresetFile, bytes);
    EXPECT_TRUE(g_lastLoadedPresetFileW.empty());
}


TEST(projectMPlaylistWideAPI, WideItemsAreLoadedWithWideFunction)
{
    PlaylistHandle playlist;

    const std::wstring filename{L"/presets/" + WarningFile};
    ASSERT_TRUE(projectm_playlist_add_presetW(playlist, filename.c_str(), false));

    projectm_playlist_set_position(playlist, 0, true);
    EXPECT_EQ(g_lastLoadedPresetFileW, filename);
    EXPECT_TRUE(g_lastLoadedPresetFile.empty());
}


TEST(projectMPlaylistWideAPI, ItemWAndItemsW)
{
    PlaylistHandle playlist;

    const std::wstring filename{L"/presets/" + WarningFile};
    ASSERT_TRUE(projectm_playlist_add_presetW(playlist, filename.c_str(), false));
    ASSERT_TRUE(projectm_playlist_add_preset(playlist, "/presets/narrow.milk", false));

    auto* item = projectm_playlist_itemW(playlist, 0);
    ASSERT_NE(item, nullptr);
    EXPECT_EQ(std::wstring(item), filename);
    projectm_playlist_free_stringW(item);

    // Narrow items are converted.
    item = projectm_playlist_itemW(playlist, 1);
    ASSERT_NE(item, nullptr);
    EXPECT_EQ(std::wstring(item), L"/presets/narrow.milk");
    projectm_playlist_free_stringW(item);

    EXPECT_EQ(projectm_playlist_itemW(playlist, 2), nullptr);

    // Wide items are converted for the narrow function.
    auto* narrowItem = projectm_playlist_item(playlist, 0);
    ASSERT_NE(narrowItem, nullptr);
    EXPECT_EQ(std::string(narrowItem), FilePath::WideToNarrow(filename));
    projectm_playlist_free_string(narrowItem);

    auto items = ItemsW(playlist);
    ASSERT_EQ(items.size(), 2);
    EXPECT_EQ(items.at(0), filename);
    EXPECT_EQ(items.at(1), L"/presets/narrow.milk");

    // Out of range start index returns an empty list.
    auto* emptyItems = projectm_playlist_itemsW(playlist, 5, 1);
    ASSERT_NE(emptyItems, nullptr);
    EXPECT_EQ(emptyItems[0], nullptr);
    projectm_playlist_free_string_arrayW(emptyItems);
}


TEST(projectMPlaylistWideAPI, AddAndInsertPresetsW)
{
    PlaylistHandle playlist;

    const wchar_t* filenames[]{L"/a.milk", nullptr, L"/b.milk", L"/a.milk"};
    EXPECT_EQ(projectm_playlist_add_presetsW(playlist, filenames, 4, false), 2);

    const wchar_t* insertFilenames[]{L"/c.milk", L"/d.milk"};
    EXPECT_EQ(projectm_playlist_insert_presetsW(playlist, insertFilenames, 2, 1, false), 2);

    EXPECT_TRUE(projectm_playlist_insert_presetW(playlist, L"/e.milk", 0, false));
    EXPECT_FALSE(projectm_playlist_insert_presetW(playlist, L"/e.milk", 0, false));

    auto items = ItemsW(playlist);
    ASSERT_EQ(items.size(), 5);
    EXPECT_EQ(items.at(0), L"/e.milk");
    EXPECT_EQ(items.at(1), L"/a.milk");
    EXPECT_EQ(items.at(2), L"/c.milk");
    EXPECT_EQ(items.at(3), L"/d.milk");
    EXPECT_EQ(items.at(4), L"/b.milk");
}


TEST(projectMPlaylistWideAPI, NarrowAndWideFilenamesAreDifferentItems)
{
    PlaylistHandle playlist;

    EXPECT_TRUE(projectm_playlist_add_preset(playlist, "/a.milk", false));
    EXPECT_TRUE(projectm_playlist_add_presetW(playlist, L"/a.milk", false));
    EXPECT_FALSE(projectm_playlist_add_presetW(playlist, L"/a.milk", false));
    EXPECT_EQ(projectm_playlist_size(playlist), 2);
}


TEST(projectMPlaylistWideAPI, SortWideItems)
{
    PlaylistHandle playlist;

    const std::wstring warningPath{L"/z/" + WarningFile};
    const wchar_t* filenames[]{warningPath.c_str(), L"/y/C_After.milk", L"/x/A_Before.milk"};
    ASSERT_EQ(projectm_playlist_add_presetsW(playlist, filenames, 3, false), 3);

    projectm_playlist_sort(playlist, 0, 3, SORT_PREDICATE_FILENAME_ONLY, SORT_ORDER_ASCENDING);

    auto items = ItemsW(playlist);
    ASSERT_EQ(items.size(), 3);
    EXPECT_EQ(items.at(0), L"/x/A_Before.milk");
    EXPECT_EQ(items.at(1), warningPath);
    EXPECT_EQ(items.at(2), L"/y/C_After.milk");

    projectm_playlist_sort(playlist, 0, 3, SORT_PREDICATE_FULL_PATH, SORT_ORDER_DESCENDING);

    items = ItemsW(playlist);
    ASSERT_EQ(items.size(), 3);
    EXPECT_EQ(items.at(0), warningPath);
    EXPECT_EQ(items.at(1), L"/y/C_After.milk");
    EXPECT_EQ(items.at(2), L"/x/A_Before.milk");
}


TEST(projectMPlaylistWideAPI, FilterW)
{
    PlaylistHandle playlist;

    const std::wstring warningFilter{L"-B_\u26A0_*"};
    const wchar_t* filters[]{warningFilter.c_str(), nullptr, L"-C_*"};
    projectm_playlist_set_filterW(playlist, filters, 3);

    size_t count{};
    auto* filterList = projectm_playlist_get_filterW(playlist, &count);
    ASSERT_EQ(count, 2);
    EXPECT_EQ(std::wstring(filterList[0]), warningFilter);
    EXPECT_EQ(std::wstring(filterList[1]), L"-C_*");
    EXPECT_EQ(filterList[2], nullptr);
    projectm_playlist_free_string_arrayW(filterList);

    // The narrow list is a converted copy.
    auto* narrowFilterList = projectm_playlist_get_filter(playlist, &count);
    ASSERT_EQ(count, 2);
    EXPECT_EQ(std::string(narrowFilterList[0]), FilePath::WideToNarrow(warningFilter));
    EXPECT_EQ(std::string(narrowFilterList[1]), "-C_*");
    projectm_playlist_free_string_array(narrowFilterList);

    const std::wstring warningPath{L"/presets/" + WarningFile};
    const wchar_t* filenames[]{L"/presets/A_Before.milk", warningPath.c_str(), L"/presets/C_After.milk"};
    EXPECT_EQ(projectm_playlist_add_presetsW(playlist, filenames, 3, false), 1);

    auto items = ItemsW(playlist);
    ASSERT_EQ(items.size(), 1);
    EXPECT_EQ(items.at(0), L"/presets/A_Before.milk");
}


TEST(projectMPlaylistWideAPI, NarrowFilterAppliesToWideItems)
{
    PlaylistHandle playlist;

    const std::wstring warningPath{L"/presets/" + WarningFile};
    const wchar_t* filenames[]{L"/presets/A_Before.milk", warningPath.c_str(), L"/presets/C_After.milk"};
    ASSERT_EQ(projectm_playlist_add_presetsW(playlist, filenames, 3, false), 3);

    const char* filters[]{"-A_*"};
    projectm_playlist_set_filter(playlist, filters, 1);
    EXPECT_EQ(projectm_playlist_apply_filter(playlist), 1);

    size_t count{};
    auto* filterList = projectm_playlist_get_filterW(playlist, &count);
    ASSERT_EQ(count, 1);
    EXPECT_EQ(std::wstring(filterList[0]), L"-A_*");
    projectm_playlist_free_string_arrayW(filterList);

    auto items = ItemsW(playlist);
    ASSERT_EQ(items.size(), 2);
    EXPECT_EQ(items.at(0), warningPath);
    EXPECT_EQ(items.at(1), L"/presets/C_After.milk");
}


namespace {

struct LoadEventData {
    std::string narrowFilename;
    std::wstring wideFilename;
    bool handleInNarrowCallback{false};
};

auto OnLoadPreset(unsigned int, const char* filename, bool, void* userData) -> bool
{
    auto* data = static_cast<LoadEventData*>(userData);
    data->narrowFilename = filename;
    return data->handleInNarrowCallback;
}

auto OnLoadPresetW(unsigned int, const wchar_t* filename, bool, void* userData) -> bool
{
    auto* data = static_cast<LoadEventData*>(userData);
    data->wideFilename = filename;
    return true;
}

} // namespace


TEST(projectMPlaylistWideAPI, PresetLoadEventW)
{
    PlaylistHandle playlist;

    const std::wstring filename{L"/presets/" + WarningFile};
    ASSERT_TRUE(projectm_playlist_add_presetW(playlist, filename.c_str(), false));

    LoadEventData data;
    projectm_playlist_set_preset_load_event_callbackW(playlist, &OnLoadPresetW, &data);

    projectm_playlist_set_position(playlist, 0, true);

    // The application handled loading the preset.
    EXPECT_EQ(data.wideFilename, filename);
    EXPECT_TRUE(g_lastLoadedPresetFileW.empty());

    // If both are set, the narrow callback is called first.
    data = {};
    data.handleInNarrowCallback = true;
    projectm_playlist_set_preset_load_event_callbackA(playlist, &OnLoadPreset, &data);

    projectm_playlist_set_position(playlist, 0, true);

    EXPECT_EQ(data.narrowFilename, FilePath::WideToNarrow(filename));
    EXPECT_TRUE(data.wideFilename.empty());
}


TEST(projectMPlaylistWideAPI, NarrowAliases)
{
    PlaylistHandle playlist;

    EXPECT_EQ(projectm_playlist_add_pathA(playlist, PROJECTM_PLAYLIST_TEST_DATA_DIR "/presets", false, false), 3);
    EXPECT_EQ(projectm_playlist_insert_pathA(playlist, PROJECTM_PLAYLIST_TEST_DATA_DIR "/presets", 0, false, true), 3);
    EXPECT_TRUE(projectm_playlist_add_presetA(playlist, "/a.milk", false));
    EXPECT_TRUE(projectm_playlist_insert_presetA(playlist, "/b.milk", 0, false));

    const char* filenames[]{"/c.milk", "/d.milk"};
    EXPECT_EQ(projectm_playlist_add_presetsA(playlist, filenames, 2, false), 2);
    const char* insertFilenames[]{"/e.milk"};
    EXPECT_EQ(projectm_playlist_insert_presetsA(playlist, insertFilenames, 1, 0, false), 1);

    EXPECT_EQ(projectm_playlist_size(playlist), 11);

    auto* item = projectm_playlist_itemA(playlist, 0);
    ASSERT_NE(item, nullptr);
    EXPECT_EQ(std::string(item), "/e.milk");
    projectm_playlist_free_stringA(item);

    auto* items = projectm_playlist_itemsA(playlist, 1, 1);
    ASSERT_NE(items[0], nullptr);
    EXPECT_EQ(std::string(items[0]), "/b.milk");
    projectm_playlist_free_string_arrayA(items);

    const char* filters[]{"-x"};
    projectm_playlist_set_filterA(playlist, filters, 1);
    size_t count{};
    auto* filterList = projectm_playlist_get_filterA(playlist, &count);
    ASSERT_EQ(count, 1);
    EXPECT_EQ(std::string(filterList[0]), "-x");
    projectm_playlist_free_string_arrayA(filterList);
}
