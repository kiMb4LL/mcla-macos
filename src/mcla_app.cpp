#include "generated/default/mcla_init.h"

#include "mcla_app.h"
#ifdef MCLA_NATIVE_METAL
#include "native_metal/renderer/mac_host.h"
#endif

#include <filesystem>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/filesystem/vfs.h>
#include <rex/logging.h>
#include <rex/runtime.h>
#include <rex/system/gpu_plugin.h>

REXCVAR_DEFINE_STRING(mcla_gpu_backend, "any", "MCLA",
                      "Graphics backend for the Xenos GPU plugin: any, vulkan, d3d12 or experimental metal");
extern const char* g_mcla_settings_path;


std::unique_ptr<rex::system::IAudioSystem> CreateMclaAudioSystem(
    rex::runtime::FunctionDispatcher* function_dispatcher);

namespace {
std::filesystem::path BundleResources() {
#ifdef MCLA_NATIVE_METAL
  auto contents = rex::filesystem::GetExecutableFolder().parent_path();
  auto resources = contents / "Resources";
  if (contents.filename() == "Contents" &&
      std::filesystem::is_directory(resources / "MCLAMetalShaders")) return resources;
#endif
  return {};
}
void BundleDefault(const char* name, const std::string& value) {
  if (rex::cvar::GetFlagSource(name) == rex::cvar::Source::kDefault)
    rex::cvar::SetFlagByName(name, value);
}
}

// Started with no options (a double-click on mcla.exe), the game should just
// run: find the extracted game next to the executable or, as the build leaves
// it, in the repository a few folders up, and load the Xenos GPU plugin.
void MclaApp::OnConfigurePaths(rex::PathConfig& paths) {
  const auto resources = BundleResources();
#ifdef MCLA_NATIVE_METAL
  if (!resources.empty()) {
    std::filesystem::create_directories(paths.user_data_root);
    paths.config_path = paths.user_data_root / MCLAMacSettingsFileName();
    static std::string settingsPath;
    settingsPath=paths.config_path.string();
    g_mcla_settings_path=settingsPath.c_str();
    auto logs = paths.user_data_root / "logs";
    std::filesystem::create_directories(logs);
    BundleDefault("log_file", (logs / "metal-beta.log").string());
    if (paths.game_data_root.empty()) paths.game_data_root = resources / "game";
  }
#endif
  if (!paths.game_data_root.empty()) {
    return;
  }
  std::filesystem::path folder = rex::filesystem::GetExecutableFolder();
  for (int level = 0; level < 5 && !folder.empty(); ++level) {
    std::error_code error;
    if (std::filesystem::exists(folder / "game" / "default.xex", error)) {
      paths.game_data_root = folder / "game";
      return;
    }
    if (folder == folder.parent_path()) {
      break;
    }
    folder = folder.parent_path();
  }
}

void MclaApp::OnPreSetup(rex::RuntimeConfig& config) {
  const auto resources = BundleResources();
#ifdef MCLA_NATIVE_METAL
  if (!resources.empty()) {
    BundleDefault("mcla_gpu_backend", "metal");
    BundleDefault("mcla_metal_native_aspect", MCLAMacNativeDisplayDefault()?"true":"false");
    BundleDefault("mcla_metal_render_height", "0");
    BundleDefault("mcla_fps", "60");
    BundleDefault("mcla_intro", "fast");
    BundleDefault("input_backend", "sdl");
    BundleDefault("mcla_button_prompts", "xbox");
    BundleDefault("hid_mappings_file", (resources / "gamecontrollerdb.txt").string());
    REXLOG_INFO("MCLA Metal Beta resources: {}", resources.string());
  }
#endif
  config.audio_factory = &CreateMclaAudioSystem;
  if (config.gpu_plugin.empty()) {
    config.gpu_plugin = "xenos";
  }

  // Left to the SDK when "any"; it then loads the plugin named by --gpu_plugin
  // with its own default backend.
  std::string backend = REXCVAR_GET(mcla_gpu_backend);
#ifdef MCLA_NATIVE_METAL
  MCLASetMacMetalActive(backend == "metal");
  if (backend == "metal") {
    config.graphics = MCLACreateMacMetalGraphics();
    return;
  }
#endif
  if (backend != "any") {
    config.graphics = rex::system::LoadGpuPlugin("xenos", backend);
    if (!config.graphics) {
      REXLOG_ERROR("could not load the xenos GPU plugin with backend '{}'", backend);
    }
  }
}

void MclaApp::OnPostSetup() {
#ifdef MCLA_NATIVE_METAL
  if(MCLAMacMetalActive())MCLAConfigureMacDisplay(runtime()->memory());
#endif
  ConfigureFrameTiming();


  // The game probes for loose city data on a "t:" drive that retail consoles
  // do not have. Give it a device so the probes fail with "not found" rather
  // than "no such device". LARecomp does the same.
  if (runtime() && runtime()->file_system()) {
    runtime()->file_system()->RegisterSymbolicLink("t:", "\\Device\\Harddisk0\\Partition1");
  }
}
