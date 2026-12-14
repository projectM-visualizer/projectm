#include "Filter.hpp"

#include <cstring>
#include <utility>

namespace libprojectM {
namespace Playlist {

namespace {

/**
 * @brief Returns a pointer to the first occurrence of the given ASCII character in a null-terminated string.
 */
template<typename CharType>
auto FindFirst(const CharType* string, char character) -> const CharType*
{
    for (; *string != 0; string++)
    {
        if (*string == static_cast<CharType>(character))
        {
            return string;
        }
    }
    return nullptr;
}

/**
 * @brief Returns a pointer to the last occurrence of the given ASCII character in a null-terminated string.
 */
template<typename CharType>
auto FindLast(const CharType* string, char character) -> const CharType*
{
    const CharType* lastOccurrence{nullptr};
    for (; *string != 0; string++)
    {
        if (*string == static_cast<CharType>(character))
        {
            lastOccurrence = string;
        }
    }
    return lastOccurrence;
}

template<typename CharType>
auto ApplyExpression(const std::basic_string<CharType>& filename, const std::basic_string<CharType>& filterExpression) -> bool
{
    // Implementation idea thanks to Robert van Engelen
    // https://www.codeproject.com/Articles/5163931/Fast-String-Matching-with-Wildcards-Globs-and-Giti

    if (filename.empty() || filterExpression.empty())
    {
        return false;
    }

    const auto* currentFilenameChar{filename.c_str()};
    const auto* currentFilterChar{filterExpression.c_str()};

    const CharType* previousFilenameChar{nullptr};
    const CharType* previousFilterChar{nullptr};

    bool inPathglob{false}; //!< True if the glob has a '**' pattern

    auto isPathSep = [](const CharType* character) {
        return *character == '/' || *character == '\\';
    };

    if (*currentFilterChar == '+' || *currentFilterChar == '-')
    {
        currentFilterChar++;
    }

    if (isPathSep(currentFilterChar))
    {
        while (*currentFilenameChar == '.' && isPathSep(&currentFilenameChar[1]))
        {
            currentFilenameChar += 2;
        }
        while (isPathSep(currentFilenameChar))
        {
            currentFilenameChar++;
        }
        currentFilterChar++;
    }
    else if (FindFirst(currentFilterChar, '/') == nullptr && FindFirst(currentFilterChar, '\\') == nullptr)
    {
        const auto *separatorUnix = FindLast(currentFilenameChar, '/');
        const auto *separatorwindows = FindLast(currentFilenameChar, '\\');
        if (separatorUnix != nullptr && separatorwindows != nullptr)
        {
            currentFilenameChar = std::min(separatorUnix, separatorwindows) + 1;
        }
        else if (separatorUnix != nullptr)
        {
            currentFilenameChar = separatorUnix + 1;
        }
        else if (separatorwindows != nullptr)
        {
            currentFilenameChar = separatorwindows + 1;
        }
    }

    while (*currentFilenameChar != '\0')
    {
        switch (*currentFilterChar)
        {
            case '*':
                previousFilenameChar = currentFilenameChar;
                previousFilterChar = currentFilterChar;

                inPathglob = false;
                currentFilterChar++;
                if (*currentFilterChar == '*')
                {
                    currentFilterChar++;
                    if (*currentFilterChar == '\0')
                    {
                        return true;
                    }
                    if (!isPathSep(currentFilterChar))
                    {
                        return false;
                    }

                    inPathglob = true;
                    currentFilterChar++;
                }

                continue;

            case '?':
                if (isPathSep(currentFilenameChar))
                {
                    break;
                }

                currentFilenameChar++;
                currentFilterChar++;
                continue;

            default:
                if (*currentFilterChar != *currentFilenameChar &&
                    !(isPathSep(currentFilterChar) && isPathSep(currentFilenameChar)))
                {
                    break;
                }
                currentFilenameChar++;
                currentFilterChar++;
                continue;
        }

        if (previousFilterChar != nullptr && (inPathglob || !isPathSep(previousFilenameChar)))
        {
            currentFilenameChar = ++previousFilenameChar;
            currentFilterChar = previousFilterChar;
            continue;
        }

        return false;
    }

    while (*currentFilterChar == '*')
    {
        currentFilterChar++;
    }

    return *currentFilterChar == '\0';
}

} // namespace

auto Filter::List() const -> const std::vector<std::string>&
{
    return m_filters;
}

void Filter::SetList(std::vector<std::string> filterList)
{
    m_filters = std::move(filterList);

    // Keep a wide-character copy, so wide filenames can be checked without converting them.
    m_filtersW.clear();
    for (const auto& filterExpression : m_filters)
    {
        m_filtersW.push_back(FilePath::NarrowToWide(filterExpression));
    }
}

auto Filter::ListW() const -> const std::vector<std::wstring>&
{
    return m_filtersW;
}

void Filter::SetListW(std::vector<std::wstring> filterList)
{
    m_filtersW = std::move(filterList);

    m_filters.clear();
    for (const auto& filterExpression : m_filtersW)
    {
        m_filters.push_back(FilePath::WideToNarrow(filterExpression));
    }
}

namespace {

template<typename CharType>
auto PassesFilters(const std::basic_string<CharType>& filename, const std::vector<std::basic_string<CharType>>& filters) -> bool
{
    for (const auto& filterExpression : filters)
    {
        if (!filterExpression.empty() && ApplyExpression(filename, filterExpression))
        {
            // Default action is "remove if filename matches".
            return filterExpression.at(0) == '+';
        }
    }

    return true;
}

} // namespace

auto Filter::Passes(const FilePath& filename) const -> bool
{
    if (filename.IsWide())
    {
        return PassesFilters(filename.Wide(), m_filtersW);
    }
    return PassesFilters(filename.Narrow(), m_filters);
}



} // namespace Playlist
} // namespace libprojectM
