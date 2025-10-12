#pragma once

// c++ headers ------------------------------------------
#include <cstddef>

#include <optional>
#include <vector>

// public project headers  ------------------------------
#include "mbase/public/platform.h"
#include "mbase/public/access.h"

#if MBASE_PLATFORM_ANDROID
struct AAssetManager;
#endif

namespace masset {

class IAssetManager {
public:
  virtual ~IAssetManager() = default;
  MBASE_DEFAULT_COPY_DISALLOW_MOVE(IAssetManager);

  static IAssetManager* Get();

#if MBASE_PLATFORM_ANDROID
  virtual void SetAndroidAssetManager(AAssetManager* android_asset_manager) = 0;
  virtual void SetAndroidContextObject(uint64_t jni_env, uint64_t context_object) = 0;
#endif

  virtual bool GetAssetLastModifiedTime(char const* asset_path, uint64_t& out_last_modified_time) = 0;

  virtual std::optional<std::vector<std::byte>> LoadAsset(char const* asset_path) = 0;

  virtual bool LoadAssetEx(
    char const* asset_path,
    std::vector<std::byte>& out_bytes,
    uint64_t& out_last_modified_time
  ) = 0;

protected:
  IAssetManager() = default;
};

} // namespace masset
