/*
** R-Type
** File description:
** RessourceManager
*/

#include "RessourceManager.hpp"
#include <algorithm>
#include <filesystem>

RessourceManager::~RessourceManager()
{
    unloadAll();
}

void RessourceManager::setLoader(AssetType type, Loader loader, Unloader unloader)
{
    Category &cat = _categories[index(type)];
    cat.loader = std::move(loader);
    cat.unloader = std::move(unloader);
}

void RessourceManager::registerAsset(AssetType type, const std::string &name, const std::string &path)
{
    Category &cat = _categories[index(type)];
    auto it = cat.entries.find(name);

    if (it == cat.entries.end()) {
        cat.entries[name].path = path;
        return;
    }
    if (it->second.path == path)
        return;
    release(cat, it->second);
    it->second = Entry{path};
}

std::size_t RessourceManager::registerDirectory(AssetType type, const std::string &dir,
                                                const std::vector<std::string> &extensions)
{
    namespace fs = std::filesystem;
    std::error_code ec;
    std::size_t count = 0;

    for (fs::recursive_directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        if (!it->is_regular_file(ec))
            continue;
        const fs::path &file = it->path();
        if (!extensions.empty() &&
            std::find(extensions.begin(), extensions.end(), file.extension().string()) == extensions.end())
            continue;
        registerAsset(type, file.stem().string(), file.generic_string());
        ++count;
    }
    return count;
}

bool RessourceManager::has(AssetType type, const std::string &name) const
{
    return _categories[index(type)].entries.count(name) > 0;
}

bool RessourceManager::isLoaded(AssetType type, const std::string &name) const
{
    const auto &entries = _categories[index(type)].entries;
    auto it = entries.find(name);

    return it != entries.end() && it->second.handle != 0;
}

const std::string &RessourceManager::path(AssetType type, const std::string &name) const
{
    static const std::string empty;
    const auto &entries = _categories[index(type)].entries;
    auto it = entries.find(name);

    return it == entries.end() ? empty : it->second.path;
}

uint32_t RessourceManager::get(AssetType type, const std::string &name)
{
    Category &cat = _categories[index(type)];
    auto it = cat.entries.find(name);

    if (it == cat.entries.end())
        return 0;
    Entry &entry = it->second;
    if (!entry.attempted && cat.loader) {
        entry.attempted = true;
        entry.handle = cat.loader(entry.path);
    }
    return entry.handle;
}

void RessourceManager::preload(AssetType type)
{
    for (auto &[name, entry] : _categories[index(type)].entries)
        get(type, name);
}

void RessourceManager::release(Category &cat, Entry &entry)
{
    if (entry.handle != 0 && cat.unloader)
        cat.unloader(entry.handle);
    entry.handle = 0;
    entry.attempted = false;
}

void RessourceManager::unload(AssetType type, const std::string &name)
{
    Category &cat = _categories[index(type)];
    auto it = cat.entries.find(name);

    if (it != cat.entries.end())
        release(cat, it->second);
}

void RessourceManager::unloadAll(AssetType type)
{
    Category &cat = _categories[index(type)];

    for (auto &[name, entry] : cat.entries)
        release(cat, entry);
}

void RessourceManager::unloadAll()
{
    for (Category &cat : _categories)
        for (auto &[name, entry] : cat.entries)
            release(cat, entry);
}
