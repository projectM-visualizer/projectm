#include "Item.hpp"

namespace libprojectM {
namespace Playlist {

Item::Item(FilePath filename)
    : m_filename(std::move(filename))
{
}


auto Item::Filename() const -> std::string
{
    return m_filename.ToNarrow();
}


auto Item::FilenameW() const -> std::wstring
{
    return m_filename.ToWide();
}


auto Item::Path() const -> const FilePath&
{
    return m_filename;
}


auto Item::operator==(const FilePath& other) const -> bool
{
    return m_filename == other;
}

} // namespace Playlist
} // namespace libprojectM
