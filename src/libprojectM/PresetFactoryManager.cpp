#include "PresetFactoryManager.hpp"

#include "FilePath.hpp"
#include "Utils.hpp"

#include <MilkdropPreset/Factory.hpp>

#include <Logging.hpp>

#include <cassert>
#include <iostream>
#include <sstream>

namespace libprojectM {

PresetFactoryManager::~PresetFactoryManager()
{
    ClearFactories();
}

void PresetFactoryManager::ClearFactories()
{
    m_factoryMap.clear();
    for (std::vector<PresetFactory*>::iterator pos = m_factoryList.begin();
         pos != m_factoryList.end(); ++pos)
    {
        assert(*pos);
        delete (*pos);
    }
    m_factoryList.clear();
}

void PresetFactoryManager::initialize()
{
    ClearFactories();

    auto* milkdropFactory = new MilkdropPreset::Factory();
    registerFactory(milkdropFactory->supportedExtensions(), milkdropFactory);
}

void PresetFactoryManager::registerFactory(const std::string& extensions, PresetFactory* factory)
{
    // Current behavior if an extension conflict occurs is to override the previous once
    std::stringstream ss(extensions);
    std::string extension;

    m_factoryList.push_back(factory);

    while (ss >> extension)
    {
        if (m_factoryMap.count(extension))
        {
            LOG_ERROR("[PresetFactoryManager] Warning: extension \"" + extension + "\" already has a factory. New factory handler ignored.");
        }
        else
        {
            m_factoryMap.insert(std::make_pair(extension, factory));
        }
    }
}


std::unique_ptr<Preset> PresetFactoryManager::CreatePresetFromFile(const std::string& filename)
{
    try
    {
        std::string extension = "." + ParseExtension(filename);

        // "idle://" without a preset name has no extension. It loads the idle preset, which is a Milkdrop preset.
        static const std::string idleProtocol{"idle://"};
        if (extension == "." && filename.compare(0, idleProtocol.length(), idleProtocol) == 0)
        {
            extension = ".milk";
        }

        return factory(extension).LoadPresetFromFile(filename);
    }
    catch (const PresetFactoryException&)
    {
        throw;
    }
    catch (const std::exception& e)
    {
        throw PresetFactoryException(e.what());
    }
    catch (...)
    {
        throw PresetFactoryException("[PresetFactoryManager] Uncaught preset factory exception.");
    }
}

std::unique_ptr<Preset> PresetFactoryManager::CreatePresetFromFile(const std::wstring& filename)
{
    // The URL schemes are ASCII, so these are handled by the narrow-character function.
    static const std::wstring idleProtocol{L"idle://"};
    static const std::wstring fileProtocol{L"file://"};
    if (filename.compare(0, idleProtocol.length(), idleProtocol) == 0)
    {
        return CreatePresetFromFile(FilePath::WideToNarrow(filename));
    }

    const FilePath path(filename.compare(0, fileProtocol.length(), fileProtocol) == 0
                            ? filename.substr(fileProtocol.length())
                            : filename);

    try
    {
        // Only the file name part is converted, it is needed for the extension and the preset's name.
        const std::string narrowFilename = FilePath::FromPath(path.ToPath().filename(), true).ToNarrow();
        const std::string extension = "." + ParseExtension(narrowFilename);

        auto& presetFactory = factory(extension);

        FilePath::InputFileStream presetStream;
        if (!path.OpenForReading(presetStream))
        {
            throw PresetFactoryException("[PresetFactoryManager] Could not open preset file \"" + path.ToNarrow() + "\".");
        }

        auto preset = presetFactory.LoadPresetFromStream(presetStream);
        if (preset)
        {
            preset->SetFilename(narrowFilename);
        }
        return preset;
    }
    catch (const PresetFactoryException&)
    {
        throw;
    }
    catch (const std::exception& e)
    {
        throw PresetFactoryException(e.what());
    }
    catch (...)
    {
        throw PresetFactoryException("[PresetFactoryManager] Uncaught preset factory exception.");
    }
}

std::unique_ptr<Preset> PresetFactoryManager::CreatePresetFromStream(const std::string& extension, std::istream& data)
{
    try
    {
        return factory(extension).LoadPresetFromStream(data);
    }
    catch (const PresetFactoryException&)
    {
        throw;
    }
    catch (const std::exception& e)
    {
        throw PresetFactoryException(e.what());
    }
    catch (...)
    {
        throw PresetFactoryException("[PresetFactoryManager] Uncaught preset factory exception.");
    }
}

PresetFactory& PresetFactoryManager::factory(const std::string& extension)
{
    if (!extensionHandled(extension))
    {
        std::string error = "[PresetFactoryManager] No preset factory associated with extension \"";
        error += extension;
        error += "\"";
        LOG_ERROR(error);
        throw PresetFactoryException(error);
    }

    return *m_factoryMap[extension];
}

bool PresetFactoryManager::extensionHandled(const std::string& extension) const
{
    return m_factoryMap.count(extension);
}

std::vector<std::string> PresetFactoryManager::extensionsHandled() const
{
    std::vector<std::string> retval;
    for (auto const& element : m_factoryMap)
    {
        retval.push_back(element.first);
    }
    return retval;
}

//CPP17: std::filesystem::path::extension
auto PresetFactoryManager::ParseExtension(const std::string& filename) -> std::string
{
    const auto start = filename.find_last_of('.');

    if (start == std::string::npos || start >= (filename.length() - 1)) {
        return "";
    }

    return Utils::ToLower(filename.substr(start + 1, filename.length()));
}

} // namespace libprojectM
