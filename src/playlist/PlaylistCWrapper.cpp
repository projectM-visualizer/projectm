#include "PlaylistCWrapper.hpp"

#include "projectM-4/callbacks.h"
#include "projectM-4/core.h"

namespace libprojectM {
namespace Playlist {

PlaylistCWrapper::PlaylistCWrapper(projectm_handle projectMInstance)
    : m_projectMInstance(projectMInstance)
{
    if (m_projectMInstance != nullptr)
    {
        projectm_set_preset_switch_requested_event_callback(m_projectMInstance, &OnPresetSwitchRequested, this);
        projectm_set_preset_switch_failed_event_callback(m_projectMInstance, &OnPresetSwitchFailed, this);
    }
}


void PlaylistCWrapper::Connect(projectm_handle projectMInstance)
{
    if (m_projectMInstance != nullptr)
    {
        projectm_set_preset_switch_requested_event_callback(m_projectMInstance, nullptr, nullptr);
        projectm_set_preset_switch_failed_event_callback(m_projectMInstance, nullptr, nullptr);
    }

    m_projectMInstance = projectMInstance;

    if (m_projectMInstance != nullptr)
    {
        projectm_set_preset_switch_requested_event_callback(m_projectMInstance, &OnPresetSwitchRequested, this);
        projectm_set_preset_switch_failed_event_callback(m_projectMInstance, &OnPresetSwitchFailed, this);
    }
}


void PlaylistCWrapper::OnPresetSwitchRequested(bool isHardCut, void* userData)
{
    if (userData == nullptr)
    {
        return;
    }

    auto* playlist = reinterpret_cast<PlaylistCWrapper*>(userData);

    try
    {
        playlist->PlayPresetIndex(playlist->NextPresetIndex(), isHardCut);
    }
    catch (PlaylistEmptyException&)
    {
    }
}


void PlaylistCWrapper::OnPresetSwitchFailed(const char* presetFilename, const char* message, void* userData)
{
    if (userData == nullptr)
    {
        return;
    }

    auto* playlist = reinterpret_cast<PlaylistCWrapper*>(userData);

    playlist->m_lastPresetSwitchFailed = true;
    playlist->m_lastFailedPresetFileName = presetFilename;
    playlist->m_lastFailedPresetError = message;

    auto lastDirection = playlist->GetLastNavigationDirection();

    if (lastDirection != NavigationDirection::Last)
    {
        // Don't let the user go back to a broken preset.
        playlist->RemoveLastHistoryEntry();
    }
}


void PlaylistCWrapper::SetRetryCount(uint32_t retryCount)
{
    m_presetSwitchRetryCount = retryCount;
}


auto PlaylistCWrapper::RetryCount() -> uint32_t
{
    return m_presetSwitchRetryCount;
}


void PlaylistCWrapper::SetPresetSwitchedCallback(projectm_playlist_preset_switched_event callback, void* userData)
{
    m_presetSwitchedEventCallback = callback;
    m_presetSwitchedEventUserData = userData;
}


void PlaylistCWrapper::SetPresetSwitchFailedCallback(projectm_playlist_preset_switch_failed_event callback, void* userData)
{
    m_presetSwitchFailedEventCallback = callback;
    m_presetSwitchFailedEventUserData = userData;
}


void PlaylistCWrapper::SetPresetSwitchFailedCallbackW(projectm_playlist_preset_switch_failed_eventW callback, void* userData)
{
    m_presetSwitchFailedEventCallbackW = callback;
    m_presetSwitchFailedEventUserDataW = userData;
}


void PlaylistCWrapper::SetPresetLoadCallbackW(projectm_playlist_preset_load_eventW callback, void* userData)
{
    m_presetLoadEventCallbackW = callback;
    m_presetLoadEventUserDataW = userData;
}


void PlaylistCWrapper::SetPresetLoadCallback(projectm_playlist_preset_load_event callback, void* userData)
{
    m_presetLoadEventCallback = callback;
    m_presetLoadEventUserData = userData;
}


void PlaylistCWrapper::PlayPresetIndex(uint32_t index, bool hardCut)
{
    m_hardCutRequested = hardCut;

    auto& playlistItems = Items();

    uint32_t failedCount = 0;
    while (true)
    {
        if (playlistItems.size() <= index)
        {
            return;
        }

        // Copy the filename, as the callbacks may change the playlist.
        const FilePath filename = playlistItems.at(index).Path();

        // If a preset load callback is set, give the application a chance to handle loading.
        // Application handled the load - return without further action.
        // The app is responsible for calling projectm_load_preset_file/data,
        // handling errors, and firing the switched event when ready.
        if (m_presetLoadEventCallback != nullptr &&
            m_presetLoadEventCallback(index, filename.ToNarrow().c_str(), hardCut, m_presetLoadEventUserData))
        {
            return;
        }
        if (m_presetLoadEventCallbackW != nullptr &&
            m_presetLoadEventCallbackW(index, filename.ToWide().c_str(), hardCut, m_presetLoadEventUserDataW))
        {
            return;
        }

        // Default behavior: load from filesystem, using the same character type the file was added with.
        if (filename.IsWide())
        {
            projectm_load_preset_fileW(m_projectMInstance, filename.Wide().c_str(), !hardCut);
        }
        else
        {
            projectm_load_preset_file(m_projectMInstance, filename.Narrow().c_str(), !hardCut);
        }

        if (!m_lastPresetSwitchFailed)
        {
            break;
        }

        m_lastFailedPresetPath = filename;

        failedCount++;

        if (failedCount >= m_presetSwitchRetryCount)
        {
            if (m_presetSwitchFailedEventCallback != nullptr)
            {
                m_presetSwitchFailedEventCallback(m_lastFailedPresetFileName.c_str(),
                                                  m_lastFailedPresetError.c_str(),
                                                  m_presetSwitchFailedEventUserData);
            }
            if (m_presetSwitchFailedEventCallbackW != nullptr)
            {
                m_presetSwitchFailedEventCallbackW(m_lastFailedPresetPath.ToWide().c_str(),
                                                   FilePath::NarrowToWide(m_lastFailedPresetError).c_str(),
                                                   m_presetSwitchFailedEventUserDataW);
            }

            return;
        }

        m_lastPresetSwitchFailed = false;

        // Remove failed preset from playlist
        RemoveItem(index);

        if (playlistItems.empty())
        {
            return;
        }

        // Set next index to proper value depending on navigation
        switch (GetLastNavigationDirection())
        {
            case NavigationDirection::Last:
                index = LastPresetIndex();
                break;
            case NavigationDirection::Next:
                index = NextPresetIndex();
                break;
            case NavigationDirection::Previous:
                index = PreviousPresetIndex();
                break;
        }
    }

    if (m_presetSwitchedEventCallback != nullptr)
    {
        m_presetSwitchedEventCallback(hardCut, index, m_presetSwitchedEventUserData);
    }
}


void PlaylistCWrapper::SetLastNavigationDirection(NavigationDirection direction)
{
    m_lastNavigationDirection = direction;
}


auto PlaylistCWrapper::GetLastNavigationDirection() const -> NavigationDirection
{
    return m_lastNavigationDirection;
}

} // namespace Playlist
} // namespace libprojectM

auto playlist_handle_to_instance(projectm_playlist_handle instance) -> libprojectM::Playlist::PlaylistCWrapper*
{
    return reinterpret_cast<libprojectM::Playlist::PlaylistCWrapper*>(instance);
}


namespace {

using libprojectM::FilePath;
using libprojectM::Playlist::Item;

/**
 * @brief Returns a newly allocated, null-terminated copy of the given string.
 */
template<typename CharType>
auto CopyToNewString(const std::basic_string<CharType>& string) -> CharType*
{
    auto* buffer = new CharType[string.length() + 1]{};
    string.copy(buffer, string.length());
    return buffer;
}

auto ItemFilename(const Item& item, char) -> std::string
{
    return item.Filename();
}

auto ItemFilename(const Item& item, wchar_t) -> std::wstring
{
    return item.FilenameW();
}

/**
 * @brief Implements projectm_playlist_items() and projectm_playlist_itemsW().
 */
template<typename CharType>
auto ItemsArray(projectm_playlist_handle instance, uint32_t start, uint32_t count) -> CharType**
{
    auto* playlist = playlist_handle_to_instance(instance);

    const auto& items = playlist->Items();

    if (start >= items.size())
    {
        auto* array = new CharType*[1]{};
        return array;
    }

    size_t endPos = std::min(static_cast<size_t>(start + count), items.size());
    auto* array = new CharType* [endPos - start + 1] {};

    for (size_t index{start}; index < endPos; index++)
    {
        array[index - start] = CopyToNewString(ItemFilename(items[index], CharType{}));
    }

    return array;
}

/**
 * @brief Implements projectm_playlist_item() and projectm_playlist_itemW().
 */
template<typename CharType>
auto ItemString(projectm_playlist_handle instance, uint32_t index) -> CharType*
{
    auto* playlist = playlist_handle_to_instance(instance);

    if (playlist->Empty() || index >= playlist->Size())
    {
        return nullptr;
    }

    return CopyToNewString(ItemFilename(playlist->Items().at(index), CharType{}));
}

/**
 * @brief Implements projectm_playlist_add_presets(), projectm_playlist_insert_presets() and their W variants.
 * @param index The index to insert the presets at, or InsertAtEnd.
 */
template<typename CharType>
auto AddPresets(projectm_playlist_handle instance, const CharType** filenames, uint32_t count,
                uint32_t index, bool allow_duplicates) -> uint32_t
{
    if (filenames == nullptr)
    {
        return 0;
    }

    auto* playlist = playlist_handle_to_instance(instance);

    uint32_t addCount{0};

    for (uint32_t filenameIndex{0}; filenameIndex < count; ++filenameIndex)
    {
        if (filenames[filenameIndex] == nullptr)
        {
            continue;
        }

        const uint32_t insertIndex = index == libprojectM::Playlist::Playlist::InsertAtEnd ? index : index + addCount;
        if (playlist->AddItem(FilePath(filenames[filenameIndex]), insertIndex, allow_duplicates))
        {
            addCount++;
        }
    }

    return addCount;
}

/**
 * @brief Implements projectm_playlist_free_string_array() and projectm_playlist_free_string_arrayW().
 */
template<typename CharType>
void FreeStringArray(CharType** array)
{
    if (array == nullptr)
    {
        return;
    }

    int index{0};
    while (array[index] != nullptr)
    {
        delete[] array[index];
        index++;
    }
    delete[] array;
}

} // namespace


void projectm_playlist_free_string(char* string)
{
    delete[] string;
}


void projectm_playlist_free_string_array(char** array)
{
    FreeStringArray(array);
}


void projectm_playlist_free_stringW(wchar_t* string)
{
    delete[] string;
}


void projectm_playlist_free_string_arrayW(wchar_t** array)
{
    FreeStringArray(array);
}


void projectm_playlist_free_stringA(char* string)
{
    projectm_playlist_free_string(string);
}


void projectm_playlist_free_string_arrayA(char** array)
{
    projectm_playlist_free_string_array(array);
}


auto projectm_playlist_create(projectm_handle projectm_instance) -> projectm_playlist_handle
{
    try
    {
        auto* instance = new libprojectM::Playlist::PlaylistCWrapper(projectm_instance);
        return reinterpret_cast<projectm_playlist*>(instance);
    }
    catch (...)
    {
    }

    return nullptr;
}


void projectm_playlist_destroy(projectm_playlist_handle instance)
{
    auto* playlist = playlist_handle_to_instance(instance);
    delete playlist;
}


void projectm_playlist_set_preset_switched_event_callback(projectm_playlist_handle instance,
                                                          projectm_playlist_preset_switched_event callback,
                                                          void* user_data)
{
    auto* playlist = playlist_handle_to_instance(instance);
    playlist->SetPresetSwitchedCallback(callback, user_data);
}


void projectm_playlist_set_preset_switch_failed_event_callback(projectm_playlist_handle instance,
                                                               projectm_playlist_preset_switch_failed_event callback,
                                                               void* user_data)
{
    auto* playlist = playlist_handle_to_instance(instance);
    playlist->SetPresetSwitchFailedCallback(callback, user_data);
}


void projectm_playlist_set_preset_load_event_callback(projectm_playlist_handle instance,
                                                      projectm_playlist_preset_load_event callback,
                                                      void* user_data)
{
    auto* playlist = playlist_handle_to_instance(instance);
    playlist->SetPresetLoadCallback(callback, user_data);
}


void projectm_playlist_connect(projectm_playlist_handle instance, projectm_handle projectm_instance)
{
    auto* playlist = playlist_handle_to_instance(instance);
    playlist->Connect(projectm_instance);
}


auto projectm_playlist_size(projectm_playlist_handle instance) -> uint32_t
{
    auto* playlist = playlist_handle_to_instance(instance);
    return playlist->Size();
}


void projectm_playlist_clear(projectm_playlist_handle instance)
{
    auto* playlist = playlist_handle_to_instance(instance);
    playlist->Clear();
}


auto projectm_playlist_items(projectm_playlist_handle instance, uint32_t start, uint32_t count) -> char**
{
    return ItemsArray<char>(instance, start, count);
}


char* projectm_playlist_item(projectm_playlist_handle instance, uint32_t index)
{
    return ItemString<char>(instance, index);
}


auto projectm_playlist_add_path(projectm_playlist_handle instance, const char* path,
                                bool recurse_subdirs, bool allow_duplicates) -> uint32_t
{
    auto* playlist = playlist_handle_to_instance(instance);

    return playlist->AddPath(path, libprojectM::Playlist::Playlist::InsertAtEnd, recurse_subdirs, allow_duplicates);
}


auto projectm_playlist_insert_path(projectm_playlist_handle instance, const char* path,
                                   uint32_t index, bool recurse_subdirs, bool allow_duplicates) -> uint32_t
{
    auto* playlist = playlist_handle_to_instance(instance);

    return playlist->AddPath(path, index, recurse_subdirs, allow_duplicates);
}


auto projectm_playlist_add_preset(projectm_playlist_handle instance, const char* filename,
                                  bool allow_duplicates) -> bool
{
    auto* playlist = playlist_handle_to_instance(instance);

    return playlist->AddItem(filename, libprojectM::Playlist::Playlist::InsertAtEnd, allow_duplicates);
}


auto projectm_playlist_insert_preset(projectm_playlist_handle instance, const char* filename,
                                     uint32_t index, bool allow_duplicates) -> bool
{
    auto* playlist = playlist_handle_to_instance(instance);

    return playlist->AddItem(filename, index, allow_duplicates);
}


uint32_t projectm_playlist_add_presets(projectm_playlist_handle instance, const char** filenames,
                                       uint32_t count, bool allow_duplicates)
{
    return AddPresets(instance, filenames, count, libprojectM::Playlist::Playlist::InsertAtEnd, allow_duplicates);
}


auto projectm_playlist_insert_presets(projectm_playlist_handle instance, const char** filenames,
                                      uint32_t count, unsigned int index, bool allow_duplicates) -> uint32_t
{
    return AddPresets(instance, filenames, count, index, allow_duplicates);
}


bool projectm_playlist_remove_preset(projectm_playlist_handle instance, uint32_t index)
{
    auto* playlist = playlist_handle_to_instance(instance);

    return playlist->RemoveItem(index);
}


uint32_t projectm_playlist_remove_presets(projectm_playlist_handle instance, uint32_t index,
                                          uint32_t count)
{
    auto* playlist = playlist_handle_to_instance(instance);

    uint32_t removeCount{0};

    for (uint32_t iteration{0}; iteration < count; ++iteration)
    {
        if (!playlist->RemoveItem(index))
        {
            // No need to iterate further, as the end of the playlist was reached.
            break;
        }

        removeCount++;
    }

    return removeCount;
}


bool projectm_playlist_get_shuffle(projectm_playlist_handle instance)
{
    auto* playlist = playlist_handle_to_instance(instance);
    return playlist->Shuffle();
}


void projectm_playlist_set_shuffle(projectm_playlist_handle instance, bool shuffle)
{
    auto* playlist = playlist_handle_to_instance(instance);
    playlist->SetShuffle(shuffle);
}


void projectm_playlist_sort(projectm_playlist_handle instance, uint32_t start_index, uint32_t count,
                            projectm_playlist_sort_predicate predicate, projectm_playlist_sort_order order)
{
    auto* playlist = playlist_handle_to_instance(instance);

    libprojectM::Playlist::Playlist::SortPredicate predicatePlaylist{libprojectM::Playlist::Playlist::SortPredicate::FullPath};
    libprojectM::Playlist::Playlist::SortOrder orderPlaylist{libprojectM::Playlist::Playlist::SortOrder::Ascending};

    if (predicate == SORT_PREDICATE_FILENAME_ONLY)
    {
        predicatePlaylist = libprojectM::Playlist::Playlist::SortPredicate::FilenameOnly;
    }

    if (order == SORT_ORDER_DESCENDING)
    {
        orderPlaylist = libprojectM::Playlist::Playlist::SortOrder::Descending;
    }

    playlist->Sort(start_index, count, predicatePlaylist, orderPlaylist);
}


uint32_t projectm_playlist_get_retry_count(projectm_playlist_handle instance)
{
    auto* playlist = playlist_handle_to_instance(instance);
    return playlist->RetryCount();
}


void projectm_playlist_set_retry_count(projectm_playlist_handle instance, uint32_t retry_count)
{
    auto* playlist = playlist_handle_to_instance(instance);
    playlist->SetRetryCount(retry_count);
}


auto projectm_playlist_get_position(projectm_playlist_handle instance) -> uint32_t
{
    auto* playlist = playlist_handle_to_instance(instance);
    try
    {
        return playlist->PresetIndex();
    }
    catch (libprojectM::Playlist::PlaylistEmptyException&)
    {
        return 0;
    }
}


auto projectm_playlist_set_position(projectm_playlist_handle instance, uint32_t new_position,
                                    bool hard_cut) -> uint32_t
{
    auto* playlist = playlist_handle_to_instance(instance);
    playlist->SetLastNavigationDirection(libprojectM::Playlist::PlaylistCWrapper::NavigationDirection::Next);
    try
    {
        auto newIndex = playlist->SetPresetIndex(new_position);
        playlist->PlayPresetIndex(newIndex, hard_cut);
        return playlist->PresetIndex();
    }
    catch (libprojectM::Playlist::PlaylistEmptyException&)
    {
        return 0;
    }
}


uint32_t projectm_playlist_play_next(projectm_playlist_handle instance, bool hard_cut)
{
    auto* playlist = playlist_handle_to_instance(instance);
    playlist->SetLastNavigationDirection(libprojectM::Playlist::PlaylistCWrapper::NavigationDirection::Next);
    try
    {
        auto newIndex = playlist->NextPresetIndex();
        playlist->PlayPresetIndex(newIndex, hard_cut);
        return playlist->PresetIndex();
    }
    catch (libprojectM::Playlist::PlaylistEmptyException&)
    {
        return 0;
    }
}


uint32_t projectm_playlist_play_previous(projectm_playlist_handle instance, bool hard_cut)
{
    auto* playlist = playlist_handle_to_instance(instance);
    playlist->SetLastNavigationDirection(libprojectM::Playlist::PlaylistCWrapper::NavigationDirection::Previous);
    try
    {
        auto newIndex = playlist->PreviousPresetIndex();
        playlist->PlayPresetIndex(newIndex, hard_cut);
        return playlist->PresetIndex();
    }
    catch (libprojectM::Playlist::PlaylistEmptyException&)
    {
        return 0;
    }
}


uint32_t projectm_playlist_play_last(projectm_playlist_handle instance, bool hard_cut)
{
    auto* playlist = playlist_handle_to_instance(instance);

    playlist->SetLastNavigationDirection(libprojectM::Playlist::PlaylistCWrapper::NavigationDirection::Last);
    try
    {
        auto newIndex = playlist->LastPresetIndex();
        playlist->PlayPresetIndex(newIndex, hard_cut);
        return playlist->PresetIndex();
    }
    catch (libprojectM::Playlist::PlaylistEmptyException&)
    {
        return 0;
    }
}


void projectm_playlist_set_filter(projectm_playlist_handle instance, const char** filter_list,
                                  size_t count)
{
    auto* playlist = playlist_handle_to_instance(instance);

    std::vector<std::string> filterList;
    for (size_t index = 0; index < count; index++)
    {
        if (filter_list[index] == nullptr)
        {
            continue;
        }
        filterList.emplace_back(filter_list[index]);
    }

    playlist->Filter().SetList(filterList);
}


auto projectm_playlist_get_filter(projectm_playlist_handle instance, size_t* count) -> char**
{
    auto* playlist = playlist_handle_to_instance(instance);

    const auto& filterList = playlist->Filter().List();

    auto* array = new char* [filterList.size() + 1] {};

    int index{0};
    for (const auto& filter : filterList)
    {
        array[index] = new char[filter.length() + 1]{};
        filter.copy(array[index], filter.length());
        index++;
    }

    *count = filterList.size();
    return array;
}


auto projectm_playlist_apply_filter(projectm_playlist_handle instance) -> size_t
{
    auto* playlist = playlist_handle_to_instance(instance);
    return playlist->ApplyFilter();
}

auto projectm_playlist_itemsW(projectm_playlist_handle instance, uint32_t start, uint32_t count) -> wchar_t**
{
    return ItemsArray<wchar_t>(instance, start, count);
}


auto projectm_playlist_itemsA(projectm_playlist_handle instance, uint32_t start, uint32_t count) -> char**
{
    return projectm_playlist_items(instance, start, count);
}


auto projectm_playlist_itemW(projectm_playlist_handle instance, uint32_t index) -> wchar_t*
{
    return ItemString<wchar_t>(instance, index);
}


auto projectm_playlist_itemA(projectm_playlist_handle instance, uint32_t index) -> char*
{
    return projectm_playlist_item(instance, index);
}


auto projectm_playlist_add_pathW(projectm_playlist_handle instance, const wchar_t* path,
                                 bool recurse_subdirs, bool allow_duplicates) -> uint32_t
{
    auto* playlist = playlist_handle_to_instance(instance);

    return playlist->AddPath(FilePath(path), libprojectM::Playlist::Playlist::InsertAtEnd, recurse_subdirs, allow_duplicates);
}


auto projectm_playlist_add_pathA(projectm_playlist_handle instance, const char* path,
                                 bool recurse_subdirs, bool allow_duplicates) -> uint32_t
{
    return projectm_playlist_add_path(instance, path, recurse_subdirs, allow_duplicates);
}


auto projectm_playlist_insert_pathW(projectm_playlist_handle instance, const wchar_t* path,
                                    uint32_t index, bool recurse_subdirs, bool allow_duplicates) -> uint32_t
{
    auto* playlist = playlist_handle_to_instance(instance);

    return playlist->AddPath(FilePath(path), index, recurse_subdirs, allow_duplicates);
}


auto projectm_playlist_insert_pathA(projectm_playlist_handle instance, const char* path,
                                    uint32_t index, bool recurse_subdirs, bool allow_duplicates) -> uint32_t
{
    return projectm_playlist_insert_path(instance, path, index, recurse_subdirs, allow_duplicates);
}


auto projectm_playlist_add_presetW(projectm_playlist_handle instance, const wchar_t* filename,
                                   bool allow_duplicates) -> bool
{
    auto* playlist = playlist_handle_to_instance(instance);

    return playlist->AddItem(FilePath(filename), libprojectM::Playlist::Playlist::InsertAtEnd, allow_duplicates);
}


auto projectm_playlist_add_presetA(projectm_playlist_handle instance, const char* filename,
                                   bool allow_duplicates) -> bool
{
    return projectm_playlist_add_preset(instance, filename, allow_duplicates);
}


auto projectm_playlist_insert_presetW(projectm_playlist_handle instance, const wchar_t* filename,
                                      uint32_t index, bool allow_duplicates) -> bool
{
    auto* playlist = playlist_handle_to_instance(instance);

    return playlist->AddItem(FilePath(filename), index, allow_duplicates);
}


auto projectm_playlist_insert_presetA(projectm_playlist_handle instance, const char* filename,
                                      uint32_t index, bool allow_duplicates) -> bool
{
    return projectm_playlist_insert_preset(instance, filename, index, allow_duplicates);
}


auto projectm_playlist_add_presetsW(projectm_playlist_handle instance, const wchar_t** filenames,
                                    uint32_t count, bool allow_duplicates) -> uint32_t
{
    return AddPresets(instance, filenames, count, libprojectM::Playlist::Playlist::InsertAtEnd, allow_duplicates);
}


auto projectm_playlist_add_presetsA(projectm_playlist_handle instance, const char** filenames,
                                    uint32_t count, bool allow_duplicates) -> uint32_t
{
    return projectm_playlist_add_presets(instance, filenames, count, allow_duplicates);
}


auto projectm_playlist_insert_presetsW(projectm_playlist_handle instance, const wchar_t** filenames,
                                       uint32_t count, unsigned int index, bool allow_duplicates) -> uint32_t
{
    return AddPresets(instance, filenames, count, index, allow_duplicates);
}


auto projectm_playlist_insert_presetsA(projectm_playlist_handle instance, const char** filenames,
                                       uint32_t count, unsigned int index, bool allow_duplicates) -> uint32_t
{
    return projectm_playlist_insert_presets(instance, filenames, count, index, allow_duplicates);
}


void projectm_playlist_set_preset_switch_failed_event_callbackW(projectm_playlist_handle instance,
                                                                projectm_playlist_preset_switch_failed_eventW callback,
                                                                void* user_data)
{
    auto* playlist = playlist_handle_to_instance(instance);
    playlist->SetPresetSwitchFailedCallbackW(callback, user_data);
}


void projectm_playlist_set_preset_switch_failed_event_callbackA(projectm_playlist_handle instance,
                                                                projectm_playlist_preset_switch_failed_eventA callback,
                                                                void* user_data)
{
    projectm_playlist_set_preset_switch_failed_event_callback(instance, callback, user_data);
}


void projectm_playlist_set_preset_load_event_callbackW(projectm_playlist_handle instance,
                                                       projectm_playlist_preset_load_eventW callback,
                                                       void* user_data)
{
    auto* playlist = playlist_handle_to_instance(instance);
    playlist->SetPresetLoadCallbackW(callback, user_data);
}


void projectm_playlist_set_preset_load_event_callbackA(projectm_playlist_handle instance,
                                                       projectm_playlist_preset_load_eventA callback,
                                                       void* user_data)
{
    projectm_playlist_set_preset_load_event_callback(instance, callback, user_data);
}


void projectm_playlist_set_filterW(projectm_playlist_handle instance, const wchar_t** filter_list,
                                   size_t count)
{
    auto* playlist = playlist_handle_to_instance(instance);

    std::vector<std::wstring> filterList;
    for (size_t index = 0; index < count; index++)
    {
        if (filter_list[index] == nullptr)
        {
            continue;
        }
        filterList.emplace_back(filter_list[index]);
    }

    playlist->Filter().SetListW(filterList);
}


void projectm_playlist_set_filterA(projectm_playlist_handle instance, const char** filter_list,
                                   size_t count)
{
    projectm_playlist_set_filter(instance, filter_list, count);
}


auto projectm_playlist_get_filterW(projectm_playlist_handle instance, size_t* count) -> wchar_t**
{
    auto* playlist = playlist_handle_to_instance(instance);

    const auto& filterList = playlist->Filter().ListW();

    auto* array = new wchar_t* [filterList.size() + 1] {};

    size_t index{0};
    for (const auto& filter : filterList)
    {
        array[index] = CopyToNewString(filter);
        index++;
    }

    *count = filterList.size();
    return array;
}


auto projectm_playlist_get_filterA(projectm_playlist_handle instance, size_t* count) -> char**
{
    return projectm_playlist_get_filter(instance, count);
}
