#pragma once

#include <FilePath.hpp>

#include <functional>
#include <string>
#include <vector>

namespace libprojectM {
namespace Renderer {

/**
 * @class FileScanner
 * @brief Simple recursive scanner which returns all files matching a given list of filename extensions.
 *
 * All extensions are matched case-insensitively.
 */
class FileScanner
{
public:
    /**
     * Callback which gets invoked for each matching file found in the given path(s).
     * path contains the full path of the file, in the same variant (narrow or wide) as the root directory
     * it was found in. basename contains the filename without path and any extensions, converted to the
     * platform's narrow file name encoding for wide paths.
     */
    using ScanCallback = std::function<void(const FilePath& path, const std::string& basename)>;

    /**
     * @brief Creates a new file scanner.
     * @param rootDirs A list of root directories to scan.
     * @param extensions A list of file extensions to search for. Matching is performed case-insensitively.
     */
	FileScanner(const std::vector<FilePath> &rootDirs, std::vector<std::string> &extensions);

    /**
     * @brief Scans the configured paths for files with valid extensions and calls the provided callback function with each match.
     * @note If root directories overlap, files will be found multiple times.
     * @param callback The callback to invoke for each matching file.
     */
	void Scan(ScanCallback callback);

private:
	std::vector<FilePath> _rootDirs; //!< List of base directories to scan recursively.
	std::vector<std::string> _extensions; //!< List of filename extensions to match.
	std::vector<FilePath::Path::string_type> _nativeExtensions; //!< The same extensions in the native string type of the file system.
};

} // namespace Renderer
} // namespace libprojectM
