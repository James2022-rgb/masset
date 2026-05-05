// TU header --------------------------------------------
#include "masset/public/masset.h"

// c++ headers ------------------------------------------
#include <filesystem>
#include <memory>
#include <mutex>
#include <chrono>

// platform detection headers ---------------------------
#include "mbase/public/platform.h"

// conditional c++ headers ------------------------------
#if MBASE_PLATFORM_WINDOWS || MBASE_PLATFORM_LINUX
# include <fstream>
#endif

// conditional platform headers -------------------------
#if MBASE_PLATFORM_ANDROID
# include <jni.h>
# include <android/asset_manager.h>
#elif MBASE_PLATFORM_WEB
# include <emscripten/emscripten.h>
# include <emscripten/fetch.h>
#endif

// public project headers  ------------------------------
#include "mbase/public/assert.h"
#include "mbase/public/log.h"
#include "mbase/public/tsa.h"

namespace masset {

static mbase::Lockable<std::mutex> s_ptr_mutex;

static std::unique_ptr<IAssetManager> s_asset_manager;

class AssetManager final : public IAssetManager {
public:
  [[nodiscard]] AssetManager() {
    std::chrono::system_clock::time_point const now = std::chrono::system_clock::now();
    timestamp_ = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch()).count());
  }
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
  void SetAndroidContextObject(uint64_t jni_env, uint64_t context_object) override {
    JNIEnv* env = reinterpret_cast<JNIEnv*>(jni_env);

    jclass context_class = env->GetObjectClass(reinterpret_cast<jobject>(context_object));
    MBASE_LOG_WARN("SetAndroidContextObject: {}", __LINE__);
    jmethodID get_package_manager_method = env->GetMethodID(context_class, "getPackageManager", "()Landroid/content/pm/PackageManager;");
    MBASE_LOG_WARN("SetAndroidContextObject: {}", __LINE__);

    MBASE_LOG_WARN("SetAndroidContextObject: {}", __LINE__);
    jobject package_manager_object = env->CallObjectMethod(reinterpret_cast<jobject>(context_object), get_package_manager_method);
    MBASE_LOG_WARN("SetAndroidContextObject: {}", __LINE__);
    jclass package_manager_class = env->GetObjectClass(package_manager_object);

    jmethodID get_package_info_method = env->GetMethodID(package_manager_class, "getPackageInfo", "(Ljava/lang/String;I)Landroid/content/pm/PackageInfo;");
    jmethodID get_package_name_method = env->GetMethodID(context_class, "getPackageName", "()Ljava/lang/String;");
    jstring package_name_string = static_cast<jstring>(env->CallObjectMethod(reinterpret_cast<jobject>(context_object), get_package_name_method));

    jobject package_info_object = env->CallObjectMethod(package_manager_object, get_package_info_method, package_name_string, 0);
    jclass package_info_class = env->GetObjectClass(package_info_object);

    jfieldID first_install_time_field = env->GetFieldID(package_info_class, "firstInstallTime", "J");
    jfieldID last_update_time_field = env->GetFieldID(package_info_class, "lastUpdateTime", "J");

    jlong first_install_time = env->GetLongField(package_info_object, first_install_time_field);
    jlong last_update_time = env->GetLongField(package_info_object, last_update_time_field);

    timestamp_ = static_cast<uint64_t>(std::max(first_install_time, last_update_time) / 1000); // Convert from milliseconds to seconds.

    MBASE_LOG_INFO("AssetManager: Android app timestamp: {}", timestamp_);
  }
#endif

  bool GetAssetLastModifiedTime(char const* asset_path, uint64_t& out_last_modified_time) override {
    std::string resolved_path_str = this->ResolveAssetPath(asset_path);

#if MBASE_PLATFORM_WINDOWS || MBASE_PLATFORM_LINUX
    {
      std::filesystem::file_time_type ftime;
      try {
        ftime = std::filesystem::last_write_time(resolved_path_str);
      }
      catch (std::filesystem::filesystem_error const& e) {
        MBASE_LOG_ERROR("AssetManager::GetAssetLastModifiedTime: Failed to get last_write_time for file: \"{}\". error: {}", resolved_path_str.c_str(), e.what());
        return false;
      }

      std::chrono::utc_clock::time_point utc = std::chrono::file_clock::to_utc(ftime);
      out_last_modified_time = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::seconds>(utc.time_since_epoch()).count());
      return true;
    }
#elif MBASE_PLATFORM_ANDROID

    AAssetManager* android_asset_manager = nullptr;
    {
      mbase::LockGuard lock(ptr_mutex_);
      android_asset_manager = android_asset_manager_;

      MBASE_ASSERT(android_asset_manager != nullptr);
    }

    AAsset* asset = AAssetManager_open(android_asset_manager, resolved_path_str.c_str(), AASSET_MODE_BUFFER);
    if (asset == nullptr) {
      MBASE_LOG_ERROR("AssetManager::GetAssetLastModifiedTime: AAssetManager_open failed: \"{}\"", resolved_path_str.c_str());
      return false;
    }

    AAsset_close(asset);

    // On Android, we cannot get the last modified time of the asset files, unless we can use `AAsset_openFileDescriptor`, which is apparently not available for "compressed" files.
    out_last_modified_time = timestamp_;
    return true;
#elif MBASE_PLATFORM_WEB
    // On Web, we cannot get the last modified time of the asset files.
    out_last_modified_time = timestamp_;
    return true;
#endif
  }

  std::optional<std::vector<std::byte>> LoadAsset([[maybe_unused]] char const* asset_path) override {
#if MBASE_PLATFORM_WINDOWS || MBASE_PLATFORM_LINUX
    std::string resolved_path_str = this->ResolveAssetPath(asset_path);

    std::fstream file(resolved_path_str, std::ios::in | std::ios::binary);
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
    std::string resolved_path_str = this->ResolveAssetPath(asset_path);

    AAssetManager* android_asset_manager = nullptr;
    {
      mbase::LockGuard lock(ptr_mutex_);
      android_asset_manager = android_asset_manager_;

      MBASE_ASSERT(android_asset_manager != nullptr);
    }

    AAsset* asset = AAssetManager_open(android_asset_manager, resolved_path_str.c_str(), AASSET_MODE_BUFFER);
    if (asset == nullptr) {
      MBASE_LOG_ERROR("AssetManager::LoadAsset: AAssetManager_open failed: \"{}\"", resolved_path_str.c_str());
      return std::nullopt;
    }

    int64_t size = AAsset_getLength64(asset);

    std::vector<std::byte> file_buffer;
    file_buffer.resize(size);

    int64_t read_size = AAsset_read(asset, file_buffer.data(), size);
    if (read_size != size) {
      MBASE_LOG_ERROR("AssetManager::LoadAsset: AAsset_read failed: \"{}s\"", resolved_path_str.c_str());
      AAsset_close(asset);
      return std::nullopt;
    }

    AAsset_close(asset);

    return file_buffer;
#elif MBASE_PLATFORM_WEB
    std::string resolved_path_str = this->ResolveAssetPath(asset_path);

    struct FetchContext {
      std::atomic<bool> done{false};
      std::atomic<bool> success{false};
      std::vector<std::byte> data;
    };

    FetchContext ctx;

    emscripten_fetch_attr_t attr;
    emscripten_fetch_attr_init(&attr);
    strcpy(attr.requestMethod, "GET");
    attr.attributes = EMSCRIPTEN_FETCH_LOAD_TO_MEMORY;
    attr.userData = &ctx;

    attr.onsuccess = [](emscripten_fetch_t* fetch) {
      FetchContext* ctx = static_cast<FetchContext*>(fetch->userData);
      printf("Fetch succeeded: %s, %llu bytes\n", fetch->url, fetch->numBytes);
      ctx->data.resize(fetch->numBytes);
      memcpy(ctx->data.data(), fetch->data, fetch->numBytes);
      ctx->success = true;
      ctx->done = true;
      emscripten_fetch_close(fetch);
    };

    attr.onerror = [](emscripten_fetch_t* fetch) {
      FetchContext* ctx = static_cast<FetchContext*>(fetch->userData);
      printf("Fetch failed: %s, HTTP status %d\n", fetch->url, fetch->status);
      ctx->success = false;
      ctx->done = true;
      emscripten_fetch_close(fetch);
    };

    printf("Fetching asset: %s\n", resolved_path_str.c_str());
    emscripten_fetch(&attr, resolved_path_str.c_str());

    // Wait for completion using ASYNCIFY
    while (!ctx.done) {
      emscripten_sleep(10);
    }

    if (!ctx.success) {
      return std::nullopt;
    }

    return std::move(ctx.data);
#else
    MBASE_LOG_ERROR("AssetManager::LoadAsset: Not implemented for this platform.");
    return std::nullopt;
#endif
  }

  bool LoadAssetEx(
    char const* asset_path,
    std::vector<std::byte>& out_bytes,
    uint64_t& out_last_modified_time
  ) override {
#if MBASE_PLATFORM_WINDOWS || MBASE_PLATFORM_LINUX
    std::string resolved_path_str = this->ResolveAssetPath(asset_path);

    std::fstream file(resolved_path_str, std::ios::in | std::ios::binary);
    if (!file.is_open()) {
      return false;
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

    out_bytes = std::move(file_buffer);
    {
      std::filesystem::file_time_type ftime;
      try {
        ftime = std::filesystem::last_write_time(resolved_path_str);
      }
      catch (std::filesystem::filesystem_error const& e) {
        MBASE_LOG_ERROR("AssetManager::LoadAssetEx: Failed to get last_write_time for file: \"{}\". error: {}", resolved_path_str, e.what());
        return false;
      }

      std::chrono::utc_clock::time_point utc = std::chrono::file_clock::to_utc(ftime);
      out_last_modified_time = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::seconds>(utc.time_since_epoch()).count());
    }

    return true;
#elif MBASE_PLATFORM_ANDROID
    std::optional<std::vector<std::byte>> opt_bytes = LoadAsset(asset_path);
    if (!opt_bytes.has_value()) {
      return false;
    }

    out_bytes = std::move(opt_bytes.value());

    // FIXME: On Android, we cannot get the last modified time of the asset files, unless we can use `AAsset_openFileDescriptor`, which is apparently not available for "compressed" files.
    out_last_modified_time = timestamp_;
    return true;
#elif MBASE_PLATFORM_WEB
    std::string resolved_path_str = this->ResolveAssetPath(asset_path);

    struct FetchContext {
      std::atomic<bool> done{false};
      std::atomic<bool> success{false};
      std::vector<std::byte> data;
    };

    FetchContext ctx;

    emscripten_fetch_attr_t attr;
    emscripten_fetch_attr_init(&attr);
    strcpy(attr.requestMethod, "GET");
    attr.attributes = EMSCRIPTEN_FETCH_LOAD_TO_MEMORY;
    attr.userData = &ctx;

    attr.onsuccess = [](emscripten_fetch_t* fetch) {
      FetchContext* ctx = static_cast<FetchContext*>(fetch->userData);
      printf("Fetch succeeded: %s, %llu bytes\n", fetch->url, fetch->numBytes);
      ctx->data.resize(fetch->numBytes);
      memcpy(ctx->data.data(), fetch->data, fetch->numBytes);
      ctx->success = true;
      ctx->done = true;
      emscripten_fetch_close(fetch);
    };

    attr.onerror = [](emscripten_fetch_t* fetch) {
      FetchContext* ctx = static_cast<FetchContext*>(fetch->userData);
      printf("Fetch failed: %s, HTTP status %d\n", fetch->url, fetch->status);
      ctx->success = false;
      ctx->done = true;
      emscripten_fetch_close(fetch);
    };

    printf("Fetching asset: %s\n", resolved_path_str.c_str());
    emscripten_fetch(&attr, resolved_path_str.c_str());

    // Wait for completion using ASYNCIFY
    while (!ctx.done) {
      emscripten_sleep(10);
    }

    if (!ctx.success) {
      return false;
    }

    out_bytes = std::move(ctx.data);

    // On Web, we cannot get the last modified time of the asset files.
    out_last_modified_time = timestamp_;
    return true;
#endif
  }

private:
  std::string ResolveAssetPath(char const* asset_path) const {
#if MBASE_PLATFORM_WINDOWS || MBASE_PLATFORM_LINUX
    // Assume that the current working directory has the "assets" directory, and `asset_path` is relative to it.
    std::filesystem::path const kRootPath = "assets";
    std::filesystem::path const resolved_path = kRootPath / asset_path;
    return resolved_path.string();
#elif MBASE_PLATFORM_ANDROID
    // The APK packs assets under `assets/assets/`: the outer `assets/` is the
    // standard APK assets root (implicit to AAssetManager_open), the inner
    // `assets/` mirrors the desktop layout. So we still prepend "assets" here.
    std::filesystem::path const kRootPath = "assets";
    std::filesystem::path const resolved_path = kRootPath / asset_path;
    return resolved_path.string();
#elif MBASE_PLATFORM_WEB
    // Assume that the "assets" directory is served at the same level as the HTML file, and `asset_path` is relative to it.
    static std::filesystem::path const kRootPath = "/assets"; // Root-relative path in the web server.
    std::filesystem::path const resolved_path = kRootPath / asset_path;
    return resolved_path.string();
#else
# error "AssetManager::ResolveAssetPath: Not implemented for this platform."
#endif
  }

  /// Assumed timestamp in Unix time of the asset files. Currently just the time of the initialization.
  uint64_t timestamp_ = 0;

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
