/*
** R-Type
** File description:
** RessourceManager
*/

#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

/// @brief Kinds of assets handled by the RessourceManager.
enum class AssetType : std::size_t {
    Texture, ///< Image (sprite sheet, background).
    Font,    ///< TrueType font.
    Sound,   ///< Short sound effect.
    Music,   ///< Streamed music.
    Count    ///< Number of asset types (always last).
};

/**
 * @brief Central cache of the assets (sprites, sounds, fonts), each loaded once.
 *
 * The core depends on no graphics library: each module (render, audio...)
 * gives its loader, the manager only handles names, paths and the cache.
 *
 * @code
 * assets.setLoader(AssetType::Texture, [&](const std::string& p) { return renderer.loadTexture(p); });
 * assets.registerDirectory(AssetType::Texture, "assets/sprites", {".gif", ".png"});
 * uint32_t tex = assets.get(AssetType::Texture, "r-typesheet1");
 * @endcode
 */
class RessourceManager {
public:
    /// Loads a file and returns its handle (0 on failure).
    using Loader = std::function<uint32_t(const std::string &path)>;
    /// Releases a handle returned by a Loader.
    using Unloader = std::function<void(uint32_t)>;

    /// @brief Builds an empty manager, with no loader.
    RessourceManager() = default;
    /// @brief Unloads every asset still loaded.
    ~RessourceManager();
    RessourceManager(const RessourceManager &) = delete;
    RessourceManager &operator=(const RessourceManager &) = delete;

    /**
     * @brief Sets the functions that load and release one type of asset.
     *
     * @param type Type of asset.
     * @param loader Function loading a file.
     * @param unloader Function releasing a handle (optional).
     */
    void setLoader(AssetType type, Loader loader, Unloader unloader = {});

    /**
     * @brief Binds a name to a file; nothing is loaded until get() is called.
     *
     * @param type Type of asset.
     * @param name Name used to get the asset.
     * @param path Path of the file.
     */
    void registerAsset(AssetType type, const std::string &name, const std::string &path);

    /**
     * @brief Registers every file of a folder (recursively), named by its file name without extension.
     *
     * @param type Type of asset.
     * @param dir Folder to scan.
     * @param extensions Extensions kept (".png"...); empty means every file.
     * @return Number of files registered.
     */
    std::size_t registerDirectory(AssetType type, const std::string &dir,
                                  const std::vector<std::string> &extensions = {});

    /// @brief Tells whether a name is registered.
    /// @param type Type of asset.
    /// @param name Name of the asset.
    /// @return true if the name is registered.
    bool has(AssetType type, const std::string &name) const;

    /// @brief Tells whether an asset is currently loaded.
    /// @param type Type of asset.
    /// @param name Name of the asset.
    /// @return true if the asset is in the cache.
    bool isLoaded(AssetType type, const std::string &name) const;

    /// @brief Path of a registered asset.
    /// @param type Type of asset.
    /// @param name Name of the asset.
    /// @return The path, or an empty string if the name is unknown.
    const std::string &path(AssetType type, const std::string &name) const;

    /**
     * @brief Loads the asset on the first call, then serves the cache.
     *
     * A failure is remembered, so it is not retried every frame.
     *
     * @param type Type of asset.
     * @param name Name of the asset.
     * @return The handle, or 0 if the name is unknown, there is no loader or loading failed.
     */
    uint32_t get(AssetType type, const std::string &name);

    /// @brief Loads every registered asset of a type (loading screen).
    /// @param type Type of asset.
    void preload(AssetType type);

    /// @brief Unloads one asset; the next get() loads it again.
    /// @param type Type of asset.
    /// @param name Name of the asset.
    void unload(AssetType type, const std::string &name);

    /// @brief Unloads every asset of a type; the ones still used are loaded again by the next get().
    /// @param type Type of asset.
    void unloadAll(AssetType type);

    /// @brief Unloads every asset of every type.
    void unloadAll();

private:
    class Entry {
    public:
        std::string path;
        uint32_t handle = 0;
        bool attempted = false;
    };
    class Category {
    public:
        Loader loader;
        Unloader unloader;
        std::unordered_map<std::string, Entry> entries;
    };

    static std::size_t index(AssetType type) { return static_cast<std::size_t>(type); }
    void release(Category &cat, Entry &entry);

    std::array<Category, static_cast<std::size_t>(AssetType::Count)> _categories;
};
