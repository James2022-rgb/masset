#pragma once

#include <cstddef>

#include <optional>
#include <vector>

#include "mbase/public/platform/platform.h"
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
#endif

  virtual std::optional<std::vector<std::byte>> LoadAsset(char const* asset_path) = 0;

protected:
  IAssetManager() = default;
};

} // namespace masset
