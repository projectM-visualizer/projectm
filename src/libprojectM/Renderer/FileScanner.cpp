#include "FileScanner.hpp"

#include "Utils.hpp"

#include <algorithm>
#include <cctype>

// Fall back to boost if compiler doesn't support C++17
#include PROJECTM_FILESYSTEM_INCLUDE
using namespace PROJECTM_FILESYSTEM_NAMESPACE::filesystem;

namespace libprojectM {
namespace Renderer {

FileScanner::FileScanner(const std::vector<FilePath>& rootDirs, std::vector<std::string>& extensions)
    : _rootDirs(rootDirs)
    , _extensions(extensions)
{
    // Convert all extensions to lower-case, and keep a copy in the file system's native string type,
    // so the extensions of the scanned files can be matched without converting each file name.
    // The extensions are ASCII, so each character can be copied as-is.
    for (auto& extension : _extensions)
    {
        Utils::ToLowerInPlace(extension);
        _nativeExtensions.emplace_back(extension.begin(), extension.end());
    }
}

void FileScanner::Scan(ScanCallback callback)
{
    for (const auto& currentPath : _rootDirs)
    {
        try
        {
            path basePath(currentPath.ToPath());
            const bool wide = currentPath.IsWide();

            if (!exists(basePath))
            {
                continue;
            }

            // Resolve any symlinks first, so we can check the type.
            while (is_symlink(basePath))
            {
                basePath = read_symlink(basePath);
            }

            // Skip regular files and other stuff
            if (!is_directory(basePath))
            {
                continue;
            }

            for (const auto& entry : recursive_directory_iterator(basePath))
            {
                // Skip files without extensions and everything that's not a normal file.
#ifdef PROJECTM_FILESYSTEM_USE_BOOST
                if (!entry.path().has_extension() || (entry.status().type() != file_type::symlink_file && entry.status().type() != file_type::regular_file))
#else
                if (!entry.path().has_extension() || (is_symlink(entry.status()) && is_regular_file(entry.status())))
#endif
                {
                    continue;
                }

                // Match the lower-case extension of the file with the provided list of valid extensions.
                // This uses the native string, as the texture paths often contain many other files, e.g.
                // presets, and converting each of these would slow down the scan.
                auto extension = entry.path().extension().native();
                for (auto& character : extension)
                {
                    if (character >= 'A' && character <= 'Z')
                    {
                        character = static_cast<path::value_type>(character - 'A' + 'a');
                    }
                }
                if (std::find(_nativeExtensions.begin(), _nativeExtensions.end(), extension) == _nativeExtensions.end())
                {
                    continue;
                }

                // Files found in a wide-character directory keep their wide-character path, so these can be
                // opened no matter which characters their names contain. In narrow-character directories,
                // file names that can't be converted to a narrow string are skipped.
                std::string baseName;
                try
                {
                    baseName = wide ? FilePath::WideToNarrow(entry.path().stem().wstring())
                                    : entry.path().stem().string();
                }
                catch (std::exception&)
                {
                    continue;
                }

                FilePath filePath;
                try
                {
                    filePath = FilePath::FromPath(entry.path(), wide);
                }
                catch (std::exception&)
                {
                    continue;
                }

                callback(filePath, baseName);
            }
        }
        catch (filesystem_error&)
        {
            // ToDo: Log error. We ignore it for now.
        }
        catch (std::exception&)
        {
            // ToDo: Log error. We ignore it for now.
        }
    }
}

} // namespace Renderer
} // namespace libprojectM
