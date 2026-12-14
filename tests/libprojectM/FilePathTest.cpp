#include <FilePath.hpp>

#include <Renderer/FileScanner.hpp>

#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

using libprojectM::FilePath;

namespace {

// "B_<U+26A0>_Warning" - U+26A0 isn't part of any ANSI code page.
const std::wstring WarningBaseName{L"B_\u26A0_Warning"};

/**
 * @return True if U+26A0 can be represented in the platform's narrow file name encoding,
 *         e.g. if it is UTF-8.
 */
auto WarningSignIsRepresentable() -> bool
{
    try
    {
        // Depending on the implementation, other characters cause an exception or are replaced.
        return FilePath::NarrowToWide(FilePath(L"\u26A0").ToPath().string()) == L"\u26A0";
    }
    catch (...)
    {
        return false;
    }
}

} // namespace


TEST(FilePath, NarrowPathIsKeptUnchanged)
{
    // Not valid UTF-8, and not necessarily valid in the active code page either.
    const std::string bytes{"/some/\xFF\xFE\x80/preset.milk"};
    const FilePath path(bytes);

    EXPECT_FALSE(path.IsWide());
    EXPECT_FALSE(path.Empty());
    EXPECT_EQ(path.Narrow(), bytes);
    EXPECT_EQ(path.ToNarrow(), bytes);
    EXPECT_TRUE(path.Wide().empty());
}


TEST(FilePath, WidePathIsKeptUnchanged)
{
    const std::wstring wide{L"/some/" + WarningBaseName + L".milk"};
    const FilePath path(wide);

    EXPECT_TRUE(path.IsWide());
    EXPECT_FALSE(path.Empty());
    EXPECT_EQ(path.Wide(), wide);
    EXPECT_EQ(path.ToWide(), wide);
    EXPECT_TRUE(path.Narrow().empty());
}


TEST(FilePath, NullPointersAreEmpty)
{
    const char* narrow{nullptr};
    const wchar_t* wide{nullptr};

    EXPECT_TRUE(FilePath(narrow).Empty());
    EXPECT_FALSE(FilePath(narrow).IsWide());
    EXPECT_TRUE(FilePath(wide).Empty());
    EXPECT_TRUE(FilePath(wide).IsWide());
    EXPECT_TRUE(FilePath().Empty());
}


TEST(FilePath, Comparison)
{
    EXPECT_EQ(FilePath("/a/b.milk"), FilePath("/a/b.milk"));
    EXPECT_EQ(FilePath(L"/a/b.milk"), FilePath(L"/a/b.milk"));
    EXPECT_NE(FilePath("/a/b.milk"), FilePath("/a/c.milk"));

    // A narrow path is never equal to a wide one.
    EXPECT_NE(FilePath("/a/b.milk"), FilePath(L"/a/b.milk"));
}


TEST(FilePath, AsciiConversion)
{
    EXPECT_EQ(FilePath(L"/a/b.milk").ToNarrow(), "/a/b.milk");
    EXPECT_EQ(FilePath("/a/b.milk").ToWide(), L"/a/b.milk");
    EXPECT_EQ(FilePath::WideToNarrow(L""), "");
    EXPECT_EQ(FilePath::NarrowToWide(""), L"");
}


TEST(FilePath, WideToNarrowReplacesOnlyUnrepresentableCharacters)
{
    const std::string narrow = FilePath::WideToNarrow(L"/some/" + WarningBaseName + L".milk");

    if (WarningSignIsRepresentable())
    {
        EXPECT_EQ(narrow, "/some/B_" + FilePath(L"\u26A0").ToPath().string() + "_Warning.milk");
    }
    else
    {
        EXPECT_EQ(narrow, "/some/B_?_Warning.milk");
    }
}


#ifndef _WIN32
TEST(FilePath, NarrowIsUtf8)
{
    EXPECT_EQ(FilePath::WideToNarrow(WarningBaseName), "B_\xE2\x9A\xA0_Warning");
    EXPECT_EQ(FilePath::NarrowToWide("B_\xE2\x9A\xA0_Warning"), WarningBaseName);
}
#endif


TEST(FilePath, ToPath)
{
    EXPECT_EQ(FilePath::FromPath(FilePath(L"/some/" + WarningBaseName + L".milk").ToPath().filename(), true).Wide(), WarningBaseName + L".milk");
    EXPECT_EQ(FilePath("/some/preset.milk").ToPath().filename().string(), "preset.milk");
}


TEST(FilePath, OpenForReading)
{
    FilePath::InputFileStream stream;
    ASSERT_TRUE(FilePath(FilePath::NarrowToWide(PROJECTM_TEST_DATA_DIR "/textures-unicode/") + WarningBaseName + L".png").OpenForReading(stream));

    std::string content;
    std::getline(stream, content);
    // The file may have been checked out with CRLF line endings.
    if (!content.empty() && content.back() == '\r')
    {
        content.pop_back();
    }
    EXPECT_EQ(content, "not an image");

    FilePath::InputFileStream missingStream;
    EXPECT_FALSE(FilePath(L"/this/file/does/not/exist.png").OpenForReading(missingStream));
}


TEST(FileScanner, WideRootDirectoryFindsAllFiles)
{
    std::vector<FilePath> rootDirs{FilePath(FilePath::NarrowToWide(PROJECTM_TEST_DATA_DIR "/textures-unicode"))};
    std::vector<std::string> extensions{".png", ".JPG"};

    libprojectM::Renderer::FileScanner scanner(rootDirs, extensions);

    std::vector<std::pair<FilePath, std::string>> files;
    scanner.Scan([&files](const FilePath& path, const std::string& baseName) {
        files.emplace_back(path, baseName);
    });

    std::sort(files.begin(), files.end(), [](const auto& left, const auto& right) {
        return left.second < right.second;
    });

    ASSERT_EQ(files.size(), 4);
    for (const auto& file : files)
    {
        EXPECT_TRUE(file.first.IsWide());
    }

    EXPECT_EQ(FilePath::FromPath(files.at(0).first.ToPath().filename(), true).Wide(), L"A_Before.png");
    EXPECT_EQ(files.at(0).second, "A_Before");
    EXPECT_EQ(FilePath::FromPath(files.at(1).first.ToPath().filename(), true).Wide(), WarningBaseName + L".png");
    EXPECT_EQ(files.at(1).second, FilePath::WideToNarrow(WarningBaseName));
    EXPECT_EQ(FilePath::FromPath(files.at(2).first.ToPath().filename(), true).Wide(), L"C_After.jpg");
    EXPECT_EQ(files.at(2).second, "C_After");
    // Extensions are matched case-insensitively.
    EXPECT_EQ(FilePath::FromPath(files.at(3).first.ToPath().filename(), true).Wide(), L"E_Upper.PNG");
    EXPECT_EQ(files.at(3).second, "E_Upper");
}


TEST(FileScanner, NarrowRootDirectorySkipsUnconvertibleFiles)
{
    std::vector<FilePath> rootDirs{FilePath(PROJECTM_TEST_DATA_DIR "/textures-unicode")};
    std::vector<std::string> extensions{".png", ".jpg"};

    libprojectM::Renderer::FileScanner scanner(rootDirs, extensions);

    std::vector<std::string> baseNames;
    scanner.Scan([&baseNames](const FilePath& path, const std::string& baseName) {
        EXPECT_FALSE(path.IsWide());
        baseNames.push_back(baseName);
    });

    std::sort(baseNames.begin(), baseNames.end());

    // The scan continues after a file that can't be converted.
    if (WarningSignIsRepresentable())
    {
        ASSERT_EQ(baseNames.size(), 4);
        EXPECT_EQ(baseNames.at(1), FilePath::WideToNarrow(WarningBaseName));
    }
    else
    {
        ASSERT_EQ(baseNames.size(), 3);
    }
    EXPECT_EQ(baseNames.front(), "A_Before");
    EXPECT_EQ(baseNames.at(baseNames.size() - 2), "C_After");
    EXPECT_EQ(baseNames.back(), "E_Upper");
}
