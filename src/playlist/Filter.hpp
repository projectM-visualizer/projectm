#pragma once

#include <libprojectM/FilePath.hpp>

#include <string>
#include <vector>

namespace libprojectM {
namespace Playlist {

/**
 * @brief Implements a simple filename globbing filter.
 *
 * See API docs of projectm_playlist_set_filter() in playlist.h for syntax details.
 */
class Filter
{
public:
    /**
     * @brief Returns the filter list.
     * @return The current filter list.
     */
    auto List() const -> const std::vector<std::string>&;

    /**
     * @brief Sets the filter list.
     * @param filterList The new filter list.
     */
    void SetList(std::vector<std::string> filterList);

    /**
     * @brief Returns the filter list as wide-character strings.
     * @return The current filter list.
     */
    auto ListW() const -> const std::vector<std::wstring>&;

    /**
     * @brief Sets the filter list from wide-character strings.
     * @param filterList The new filter list.
     */
    void SetListW(std::vector<std::wstring> filterList);

    /**
     * @brief Applies the current filter list to the filename.
     *
     * This will apply all rules in order, and return true if the filename should be included
     * in the playlist. If no rule matches or the filter list is empty, the filename will pass.
     *
     * Narrow filenames are checked against the narrow filter list, wide filenames against the wide one.
     *
     * @param filename The filename to check.
     * @return True if the filename passes the filter, false if it should b skipped.
     */
    auto Passes(const FilePath& filename) const -> bool;

private:
    std::vector<std::string> m_filters;   //!< List of filters to apply.
    std::vector<std::wstring> m_filtersW; //!< The same list of filters, as wide-character strings.
};

} // namespace Playlist
} // namespace libprojectM
