// my header --------------------------------------------
#include "masset/public/masset.h"

// c++ headers ------------------------------------------
#include <memory>
#include <mutex>

// project headers --------------------------------------
#include "mbase/public/platform/platform.h"
#include "mbase/public/log/log.h"

// conditional c++ headers ------------------------------
#if MBASE_PLATFORM_WINDOWS
# include <filesystem>
# include <fstream>
#endif

namespace masset {

static std::mutex s_ptr_mutex;

static std::unique_ptr<IAssetManager> s_asset_manager;

class AssetManager final : public IAssetManager {
public:
  [[nodiscard]] AssetManager() = default;
  ~AssetManager() override = default;
  MBASE_DISALLOW_COPY_MOVE(AssetManager);

  //
  // IAssetManager implementation
  //

  std::optional<std::vector<std::byte>> LoadAsset(char const* asset_path) override {
#if MBASE_PLATFORM_WINDOWS || MBASE_PLATFORM_LINUX
    std::filesystem::path const kRootPath = "asset";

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
#else
    MBASE_LOG_ERROR("AssetManager::LoadAsset: Not implemented for this platform.");
    return std::nullopt;
#endif
  }

private:
};

IAssetManager* IAssetManager::Get() {
  std::lock_guard<std::mutex> lock(s_ptr_mutex);
  if (s_asset_manager == nullptr) {
    s_asset_manager = std::make_unique<AssetManager>();
  }
  return s_asset_manager.get();
}

} // namespace masset
