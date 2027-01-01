/**
 * @file FilePath.hpp
 * @brief A file name or path, stored as either a narrow (char) or a wide (wchar_t) string.
 *
 * The API has a narrow and a wide variant of all functions taking or returning file names. Both pass
 * the strings through unchanged, so the application decides on the encoding: narrow strings are used
 * as-is for the file system calls, e.g. in the active ANSI code page on Windows, while wide strings
 * are used natively on Windows, so file names with any characters work there. Applications should use
 * one of the variants, and not mix them.
 *
 * A FilePath keeps the string in the variant it was created from, so no conversion is needed when
 * it is used later on, e.g. when scanning directories or opening files. Only if a string is needed
 * in the other variant, e.g. if an application mixes the narrow and wide functions, it is converted
 * with std::filesystem::path (or boost::filesystem::path), which uses the platform's encoding for
 * narrow file names: the active ANSI code page on Windows, usually UTF-8 elsewhere.
 *
 * This header is used by both the core and the playlist library.
 */
#pragma once

#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

#include PROJECTM_FILESYSTEM_INCLUDE

#ifdef PROJECTM_FILESYSTEM_USE_BOOST
#include <boost/filesystem/fstream.hpp>
#else
#include <fstream>
#endif

namespace libprojectM {

class FilePath
{
public:
    using Path = PROJECTM_FILESYSTEM_NAMESPACE::filesystem::path;

#ifdef PROJECTM_FILESYSTEM_USE_BOOST
    using InputFileStream = boost::filesystem::ifstream;
#else
    using InputFileStream = std::ifstream;
#endif

    FilePath() = default;

    /**
     * @brief Creates a narrow file path.
     * @param path The path, in the platform's narrow file name encoding.
     */
    FilePath(std::string path)
        : m_narrow(std::move(path))
    {
    }

    /**
     * @brief Creates a narrow file path.
     * @param path The path, in the platform's narrow file name encoding. nullptr is the same as an empty string.
     */
    FilePath(const char* path)
        : m_narrow(path != nullptr ? path : "")
    {
    }

    /**
     * @brief Creates a wide file path.
     * @param path The path.
     */
    FilePath(std::wstring path)
        : m_wide(std::move(path))
        , m_isWide(true)
    {
    }

    /**
     * @brief Creates a wide file path.
     * @param path The path. nullptr is the same as an empty string.
     */
    FilePath(const wchar_t* path)
        : m_wide(path != nullptr ? path : L"")
        , m_isWide(true)
    {
    }

    /**
     * @brief Creates a file path from a file system path, in the given variant.
     *
     * For the narrow variant, this throws an exception on Windows if the path contains characters that
     * the active ANSI code page can't represent.
     *
     * @param path The file system path.
     * @param wide True to create a wide file path, false for a narrow one.
     * @return The file path.
     */
    static auto FromPath(const Path& path, bool wide) -> FilePath
    {
        if (wide)
        {
            return {PathToWide(path)};
        }

        std::string narrow = path.string();
#ifdef PROJECTM_FILESYSTEM_USE_BOOST
        // On Windows, Boost replaces such characters by a question mark instead of throwing an exception.
        if (Path(narrow).native() != path.native())
        {
            throw std::range_error("File name can't be represented as a narrow string.");
        }
#endif
        return {std::move(narrow)};
    }

    /**
     * @return True if the path is stored as a wide string, false if it is a narrow string.
     */
    auto IsWide() const -> bool
    {
        return m_isWide;
    }

    /**
     * @return True if the path is empty.
     */
    auto Empty() const -> bool
    {
        return m_isWide ? m_wide.empty() : m_narrow.empty();
    }

    /**
     * @return The narrow path as stored. Empty if this is a wide path.
     */
    auto Narrow() const -> const std::string&
    {
        return m_narrow;
    }

    /**
     * @return The wide path as stored. Empty if this is a narrow path.
     */
    auto Wide() const -> const std::wstring&
    {
        return m_wide;
    }

    /**
     * @brief Returns the path as a narrow string, converting it if it's a wide path.
     *
     * Characters that can't be represented in the platform's narrow file name encoding are replaced
     * by a question mark.
     * @return The narrow path.
     */
    auto ToNarrow() const -> std::string
    {
        return m_isWide ? WideToNarrow(m_wide) : m_narrow;
    }

    /**
     * @brief Returns the path as a wide string, converting it if it's a narrow path.
     *
     * Characters that can't be converted, e.g. invalid UTF-8 sequences, are replaced by a question mark.
     * @return The wide path.
     */
    auto ToWide() const -> std::wstring
    {
        return m_isWide ? m_wide : NarrowToWide(m_narrow);
    }

    /**
     * @return The path as a file system path, created from the stored string.
     */
    auto ToPath() const -> Path
    {
        if (m_isWide)
        {
            return WideToPath(m_wide);
        }
        return {m_narrow};
    }

    /**
     * @brief Opens the file for reading in binary mode.
     * @param stream The file stream to open the file with.
     * @return True if the file was opened, false if not.
     */
    auto OpenForReading(InputFileStream& stream) const -> bool
    {
        stream.open(ToPath(), std::ios_base::in | std::ios_base::binary);
        return stream.is_open();
    }

    auto operator==(const FilePath& other) const -> bool
    {
        return m_isWide == other.m_isWide && m_narrow == other.m_narrow && m_wide == other.m_wide;
    }

    auto operator!=(const FilePath& other) const -> bool
    {
        return !(*this == other);
    }

    /**
     * @brief Converts a wide string to the platform's narrow file name encoding.
     *
     * Characters that can't be represented are replaced by a question mark.
     * @param wide The wide string.
     * @return The narrow string.
     */
    static auto WideToNarrow(const std::wstring& wide) -> std::string
    {
        try
        {
            return WideToPath(wide).string();
        }
        catch (...)
        {
        }

        // Convert character by character, so only the characters that can't be represented are replaced.
        std::string narrow;
        for (size_t index = 0; index < wide.size();)
        {
            size_t length = 1;
            if (sizeof(wchar_t) == 2 && index + 1 < wide.size() &&
                wide[index] >= 0xD800 && wide[index] <= 0xDBFF)
            {
                length = 2; // UTF-16 surrogate pair
            }

            try
            {
                narrow += WideToPath(wide.substr(index, length)).string();
            }
            catch (...)
            {
                narrow += '?';
            }

            index += length;
        }
        return narrow;
    }

    /**
     * @brief Converts a string in the platform's narrow file name encoding to a wide string.
     *
     * Bytes that can't be converted are replaced by a question mark.
     * @param narrow The narrow string.
     * @return The wide string.
     */
    static auto NarrowToWide(const std::string& narrow) -> std::wstring
    {
        try
        {
            return PathToWide(Path(narrow));
        }
        catch (...)
        {
        }

        std::wstring wide;
        for (char character : narrow)
        {
            try
            {
                wide += PathToWide(Path(std::string(1, character)));
            }
            catch (...)
            {
                wide += L'?';
            }
        }
        return wide;
    }

private:
#ifndef PROJECTM_FILESYSTEM_USE_BOOST
    //! The Unicode character type with the same size as wchar_t.
    using UnicodeChar = std::conditional<sizeof(wchar_t) == sizeof(char16_t), char16_t, char32_t>::type;
#endif

    /**
     * @brief Creates a file system path from a wide string.
     *
     * Where file names are narrow, this doesn't use the wchar_t constructor of std::filesystem::path:
     * up to GCC 11.4, libstdc++ converts wchar_t with the "C" locale, no matter which one is set, and
     * throws an exception for all non-ASCII characters. Unicode strings are always converted properly.
     *
     * @param wide The wide string.
     * @return The file system path.
     */
    static auto WideToPath(const std::wstring& wide) -> Path
    {
#ifndef PROJECTM_FILESYSTEM_USE_BOOST
        if constexpr (!std::is_same<Path::value_type, wchar_t>::value)
        {
            return {std::basic_string<UnicodeChar>(wide.begin(), wide.end())};
        }
#endif
        return {wide};
    }

    /**
     * @brief Returns a file system path as a wide string. See WideToPath() for details.
     * @param path The file system path.
     * @return The wide string.
     */
    static auto PathToWide(const Path& path) -> std::wstring
    {
#ifndef PROJECTM_FILESYSTEM_USE_BOOST
        if constexpr (!std::is_same<Path::value_type, wchar_t>::value)
        {
            const auto unicode = path.string<UnicodeChar>();
            return std::wstring(unicode.begin(), unicode.end());
        }
#endif
        return path.wstring();
    }

    std::string m_narrow;  //!< The narrow path, if m_isWide is false.
    std::wstring m_wide;   //!< The wide path, if m_isWide is true.
    bool m_isWide{false}; //!< True if the path is stored as a wide string.
};

} // namespace libprojectM
