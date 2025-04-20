// my header --------------------------------------------
#include "masset/public/masset.h"

// c++ headers ------------------------------------------
#include <memory>
#include <mutex>

// project headers --------------------------------------
#include "mbase/public/assert.h"
#include "mbase/public/log/log.h"
#include "mbase/public/tsa.h"

// conditional c++ headers ------------------------------
#if MBASE_PLATFORM_WINDOWS || MBASE_PLATFORM_LINUX
# include <filesystem>
# include <fstream>
#endif

// conditional external headers --------------------------
#if MBASE_PLATFORM_ANDROID
# include <android/asset_manager.h>
#endif

namespace masset {

static mbase::Lockable<std::mutex> s_ptr_mutex;

static std::unique_ptr<IAssetManager> s_asset_manager;

class AssetManager final : public IAssetManager {
public:
  [[nodiscard]] AssetManager() = default;
  ~AssetManager() override = default;
  MBASE_DISALLOW_COPY_MOVE(AssetManager);

  //
  // IAssetManager implementation
  //

#if MBASE_PLATFORM_ANDROID
  void SetAndroidAssetManager(AAssetManager* android_asset_manager) override {
    mbase::LockGuard lock(ptr_mutex_);
    android_asset_manager_ = android_asset_manager;
  }
#endif

  std::optional<std::vector<std::byte>> LoadAsset([[maybe_unused]] char const* asset_path) override {
#if MBASE_PLATFORM_WINDOWS || MBASE_PLATFORM_LINUX
    // Assume that the current working directory has the "assets" directory, and `asset_path` is relative to it.
    std::filesystem::path const kRootPath = "assets";
    std::filesystem::path const kResolvedPath = kRootPath / asset_path;

    std::fstream file(kResolvedPath, std::ios::in | std::ios::binary);
    if (!file.is_open()) {
      return std::nullopt;
    }

    std::streampos size = 0;
    {
      file.seekg(0, std::ios::end);
      size = file.tellg();
      file.seekg(0, std::ios::beg);
    }

    std::vector<std::byte> file_buffer;
    file_buffer.resize(size);
    file.read(reinterpret_cast<char*>(file_buffer.data()), size);

    return file_buffer;
#elif MBASE_PLATFORM_ANDROID
    // Assume that the install-time asset directory has the "assets" directory, and `asset_path` is relative to it.
    std::filesystem::path const kRootPath = "assets";
    std::filesystem::path const kResolvedPath = kRootPath / asset_path;

    AAssetManager* android_asset_manager = nullptr;
    {
      mbase::LockGuard lock(ptr_mutex_);
      android_asset_manager = android_asset_manager_;

      MBASE_ASSERT(android_asset_manager != nullptr);
    }

    AAsset* asset = AAssetManager_open(android_asset_manager, kResolvedPath.string().c_str(), AASSET_MODE_BUFFER);
    if (asset == nullptr) {
      MBASE_LOG_ERROR("AssetManager::LoadAsset: AAssetManager_open failed: \"{}\"", kResolvedPath.string().c_str());
      return std::nullopt;
    }

    int64_t size = AAsset_getLength64(asset);

    std::vector<std::byte> file_buffer;
    file_buffer.resize(size);

    int64_t read_size = AAsset_read(asset, file_buffer.data(), size);
    if (read_size != size) {
      MBASE_LOG_ERROR("AssetManager::LoadAsset: AAsset_read failed: \"{}s\"", kResolvedPath.string().c_str());
      AAsset_close(asset);
      return std::nullopt;
    }

    AAsset_close(asset);

    return file_buffer;
#else
    MBASE_LOG_ERROR("AssetManager::LoadAsset: Not implemented for this platform.");
    return std::nullopt;
#endif
  }

private:
  mbase::Lockable<std::mutex> ptr_mutex_;

#if MBASE_PLATFORM_ANDROID
  AAssetManager* android_asset_manager_ MBASE_GUARDED_BY(ptr_mutex_) = nullptr;
#endif
};

IAssetManager* IAssetManager::Get() {
  mbase::LockGuard lock(s_ptr_mutex);
  if (s_asset_manager == nullptr) {
    s_asset_manager = std::make_unique<AssetManager>();
  }
  return s_asset_manager.get();
}

} // namespace masset
