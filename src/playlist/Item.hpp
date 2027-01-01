#pragma once

#include <libprojectM/FilePath.hpp>

#include <string>

namespace libprojectM {
namespace Playlist {

class Item
{
public:
    Item() = delete;

    explicit Item(FilePath filename);

    /**
     * @brief Returns the filename of the playlist item as a narrow-character string.
     *
     * Wide-character filenames are converted to the platform's narrow file name encoding.
     *
     * @return The full path and filename of the playlist item.
     */
    auto Filename() const -> std::string;

    /**
     * @brief Returns the filename of the playlist item as a wide-character string.
     *
     * Narrow-character filenames are converted from the platform's narrow file name encoding.
     *
     * @return The full path and filename of the playlist item.
     */
    auto FilenameW() const -> std::wstring;

    /**
     * @brief Returns the filename of the playlist item as it was added, either narrow or wide.
     * @return The full path and filename of the playlist item.
     */
    auto Path() const -> const FilePath&;

    /**
     * @brief Filename comparator.
     * @param other The preset filename to compare.
     * @return True if the filename of the current item is equal to the given one, false if not.
     *         A narrow filename is never equal to a wide one.
     */
    auto operator==(const FilePath& other) const -> bool;

private:
    FilePath m_filename;
};

} // namespace Playlist
} // namespace libprojectM
