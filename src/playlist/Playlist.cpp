#include "Playlist.hpp"

#include <algorithm>
#include <chrono>

// Fall back to boost if compiler doesn't support C++17
#include PROJECTM_FILESYSTEM_INCLUDE
using namespace PROJECTM_FILESYSTEM_NAMESPACE::filesystem;

namespace libprojectM {
namespace Playlist {

const char* PlaylistEmptyException::what() const noexcept
{
    return "Playlist is empty";
}

Playlist::Playlist()
{
    m_randomGenerator.seed(static_cast<unsigned int>(std::chrono::system_clock::now().time_since_epoch().count()));
}


uint32_t Playlist::Size() const
{
    return static_cast<uint32_t>(m_items.size());
}


bool Playlist::Empty() const
{
    return m_items.empty();
}


void Playlist::Clear()
{
    m_presetHistory.clear();
    m_items.clear();
}


const std::vector<Item>& Playlist::Items() const
{
    return m_items;
}


bool Playlist::AddItem(const FilePath& filename, uint32_t index, bool allowDuplicates)
{
    if (filename.Empty())
    {
        return false;
    }

    if (!m_filter.Passes(filename))
    {
        return false;
    }

    if (!allowDuplicates)
    {
        if (std::find(m_items.begin(), m_items.end(), filename) != m_items.end())
        {
            return false;
        }
    }

    if (index >= m_items.size())
    {
        m_items.emplace_back(filename);
    }
    else
    {
        // Increment indices of items equal or grater than the newly added index.
        for (auto& historyItem : m_presetHistory)
        {
            if (historyItem >= index)
            {
                historyItem++;
            }
        }


        m_items.emplace(m_items.cbegin() + index, filename);
    }

    return true;
}


auto Playlist::AddPath(const FilePath& path, uint32_t index, bool recursive, bool allowDuplicates) -> uint32_t
{
    uint32_t presetsAdded{0};

    // Files found in a wide-character path are added with their wide-character names.
    const bool wide = path.IsWide();

    // Note: AddItem() already increments the playback history indices for each inserted item.
    auto addEntry = [&](const directory_entry& entry) {
        if (!is_regular_file(entry) || entry.path().extension() != ".milk")
        {
            return;
        }

        FilePath filename;
        try
        {
            filename = FilePath::FromPath(entry.path(), wide);
        }
        catch (std::exception&)
        {
            // The file name can't be represented as a narrow string, e.g. on Windows if it contains
            // characters outside the active ANSI code page. Skip it instead of aborting the whole scan.
            // Use a wide-character path to add these files.
            return;
        }

        uint32_t currentIndex{InsertAtEnd};
        if (index < InsertAtEnd)
        {
            currentIndex = index + presetsAdded;
        }
        if (AddItem(filename, currentIndex, allowDuplicates))
        {
            presetsAdded++;
        }
    };

    try
    {
        const auto basePath = path.ToPath();

        if (recursive)
        {
            for (const auto& entry : recursive_directory_iterator(basePath))
            {
                addEntry(entry);
            }
        }
        else
        {
            for (const auto& entry : directory_iterator(basePath))
            {
                addEntry(entry);
            }
        }
    }
    catch (std::exception&)
    {
        // Todo: Add failure feedback
    }

    return presetsAdded;
}


auto Playlist::RemoveItem(uint32_t index) -> bool
{
    if (index >= m_items.size())
    {
        return false;
    }

    // Remove item from history and decrement indices of items after the removed index.
    for (auto it = begin(m_presetHistory); it != end(m_presetHistory);)
    {
        if (*it == index)
        {
            it = m_presetHistory.erase(it);
            continue;
        }

        if (*it > index)
        {
            (*it)--;
        }

        ++it;
    }

    m_items.erase(m_items.cbegin() + index);

    return true;
}


void Playlist::SetShuffle(bool enabled)
{
    m_shuffle = enabled;
}


auto Playlist::Shuffle() const -> bool
{
    return m_shuffle;
}


void Playlist::Sort(uint32_t startIndex, uint32_t count,
                    Playlist::SortPredicate predicate, Playlist::SortOrder order)
{
    if (startIndex >= m_items.size())
    {
        return;
    }

    if (startIndex + count >= m_items.size())
    {
        count = static_cast<uint32_t>(m_items.size() - startIndex);
    }

    m_presetHistory.clear();

    // Wide-character filenames are compared as such. If the range contains any narrow filenames,
    // all are compared as narrow strings, so all items use the same order.
    const auto first = m_items.begin() + startIndex;
    const auto last = m_items.begin() + startIndex + count;
    if (std::all_of(first, last, [](const Item& item) { return item.Path().IsWide(); }))
    {
        SortItems<std::wstring>(first, last, predicate, order);
    }
    else
    {
        SortItems<std::string>(first, last, predicate, order);
    }
}


namespace {

template<typename StringType>
auto ItemFilename(const Item& item) -> StringType;

template<>
auto ItemFilename<std::string>(const Item& item) -> std::string
{
    return item.Filename();
}

template<>
auto ItemFilename<std::wstring>(const Item& item) -> std::wstring
{
    return item.Path().Wide();
}

/**
 * @brief Returns the string an item is sorted by.
 */
template<typename StringType>
auto SortKey(const Item& item, Playlist::SortPredicate predicate) -> StringType
{
    StringType filename = ItemFilename<StringType>(item);

    if (predicate == Playlist::SortPredicate::FilenameOnly)
    {
        // Same as path(filename).filename(), without converting the string. The path separators are ASCII characters.
        for (size_t index = filename.length(); index > 0; index--)
        {
            const auto character = filename[index - 1];
            if (character == '/'
#ifdef _WIN32
                || character == '\\'
#endif
            )
            {
                filename.erase(0, index);
                break;
            }
        }
    }

    return filename;
}

} // namespace

template<typename StringType>
void Playlist::SortItems(std::vector<Item>::iterator first, std::vector<Item>::iterator last,
                         SortPredicate predicate, SortOrder order)
{
    std::sort(first, last,
              [predicate, order](const Item& left, const Item& right) {
                  StringType leftFilename = SortKey<StringType>(left, predicate);
                  StringType rightFilename = SortKey<StringType>(right, predicate);

                  switch (order)
                  {
                      case SortOrder::Ascending:
                          return std::lexicographical_compare(leftFilename.begin(), leftFilename.end(),
                                                              rightFilename.begin(), rightFilename.end());
                      case SortOrder::Descending:
                          return std::lexicographical_compare(rightFilename.begin(), rightFilename.end(),
                                                              leftFilename.begin(), leftFilename.end());
                  }

                  return false;
              });
}


auto Playlist::NextPresetIndex() -> uint32_t
{
    if (m_items.empty())
    {
        throw PlaylistEmptyException();
    }

    AddCurrentPresetIndexToHistory();

    if (m_shuffle)
    {
        std::uniform_int_distribution<uint32_t> randomDistribution(0, static_cast<uint32_t>(m_items.size() - 1));
        m_currentPosition = randomDistribution(m_randomGenerator);
    }
    else
    {
        m_currentPosition++;
        if (m_currentPosition >= m_items.size())
        {
            m_currentPosition = 0;
        }
    }

    return m_currentPosition;
}


auto Playlist::PreviousPresetIndex() -> uint32_t
{
    if (m_items.empty())
    {
        throw PlaylistEmptyException();
    }

    AddCurrentPresetIndexToHistory();

    if (m_shuffle)
    {
        std::uniform_int_distribution<uint32_t> randomDistribution(0, static_cast<uint32_t>(m_items.size() - 1));
        m_currentPosition = randomDistribution(m_randomGenerator);
    }
    else
    {
        if (m_currentPosition == 0)
        {
            m_currentPosition = static_cast<uint32_t>(m_items.size() - 1);
        }
        else
        {
            m_currentPosition--;
        }
    }

    return m_currentPosition;
}

auto Playlist::LastPresetIndex() -> uint32_t
{
    if (m_items.empty())
    {
        throw PlaylistEmptyException();
    }

    if (!m_presetHistory.empty())
    {
        m_currentPosition = m_presetHistory.back();
        m_presetHistory.pop_back();
    }
    else
    {
        m_currentPosition = PreviousPresetIndex();
        // Remove added history item again to prevent ping-pong behavior
        m_presetHistory.pop_back();
    }

    return m_currentPosition;
}


auto Playlist::PresetIndex() const -> uint32_t
{
    if (m_items.empty())
    {
        throw PlaylistEmptyException();
    }

    return m_currentPosition;
}


auto Playlist::SetPresetIndex(uint32_t presetIndex) -> uint32_t
{
    if (m_items.empty())
    {
        throw PlaylistEmptyException();
    }

    AddCurrentPresetIndexToHistory();

    if (presetIndex == m_currentPosition)
    {
        return m_currentPosition;
    }

    m_currentPosition = presetIndex;

    if (m_currentPosition >= m_items.size())
    {
        m_currentPosition = 0;
    }

    return m_currentPosition;
}


void Playlist::RemoveLastHistoryEntry()
{
    if (!m_presetHistory.empty())
    {
        m_presetHistory.pop_back();
    }
}


auto Playlist::HistoryItems() const -> std::vector<uint32_t>
{
    std::vector<uint32_t> items;
    std::copy(begin(m_presetHistory), end(m_presetHistory), std::back_inserter(items));

    return items;
}


auto Playlist::Filter() -> class Filter&
{
    return m_filter;
}


auto Playlist::ApplyFilter() -> uint32_t
{
    uint32_t itemsRemoved{};

    for (auto it = begin(m_items); it != end(m_items);)
    {
        if (!m_filter.Passes(it->Path()))
        {
            it = m_items.erase(it);
            itemsRemoved++;
        }
        else
        {
            ++it;
        }
    }

    if (itemsRemoved != 0)
    {
        m_presetHistory.clear();
    }

    return itemsRemoved;
}


void Playlist::AddCurrentPresetIndexToHistory()
{
    // No duplicate entries.
    if (!m_presetHistory.empty() && m_currentPosition == m_presetHistory.back())
    {
        return;
    }

    m_presetHistory.push_back(m_currentPosition);
    if (m_presetHistory.size() > MaxHistoryItems)
    {
        m_presetHistory.pop_front();
    }
}


} // namespace Playlist
} // namespace libprojectM
