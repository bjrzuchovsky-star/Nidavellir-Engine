#pragma once

#include <cstdint>
#include <string>

namespace ts {
namespace tombstone {
namespace editor {

// Editor user settings persisted under the config directory.
//
// Default paths (relative to process cwd, portable -- no machine-absolute
// paths):
//   config file:     ./TombStoneConfig/settings.json
//   projects_root:   ./TombStoneProjects
//
// Change projects_root from the Settings screen; the project list reloads
// from the new folder. Local config + projects dirs are gitignored.
struct Settings {
  std::string projects_root = "./TombStoneProjects";
  std::string username;                 // last Steam persona or offline name
  bool auto_login_dev = false;          // retired; read from old settings.json and ignored
  std::string theme = "forge";          // "forge" | "dusk"/"dark" | "light"
  std::string graphics_api;             // "" = pick Vulkan if it starts, else OpenGL. Then "gl" | "vk" | "dx12"
  std::string last_project_path;        // last opened project folder
  // The Vault (asset library shared by every realm; see docs/vault.md).
  std::string vault_backend = "local";  // "local" | "remote"
  std::string vault_local_dir;          // "" = Documents/TombStone/Vault
  std::string vault_url;                // ts_vault server, e.g. https://vault.example.com
  std::string vault_api_key;            // sent as a Bearer token; never logged
  // Update notifier (docs/updates.md).
  bool check_updates_on_start = true;   // ask GitHub for a newer release (Project Manager)
  std::string update_skip_version;      // "Skip this version" (e.g. "0.2.0")
  std::string update_last_check;        // unix seconds of the last check ("" = never)
  std::string update_cached_version;    // latest release seen then (e.g. "0.2.0")
  std::string update_cached_url;        // its release page (html_url)
  // Tools: Blender for .blend import ("" = find it: TS_BLENDER, PATH,
  // registry, Program Files, Store / winget, Steam libraries).
  std::string blender_path;
  // Script editor for "Open" on a script: "auto" | "vscode" | "vs" | "os".
  std::string script_editor = "auto";
  // Source engine formats (.mdl / .vtf / .vmt / .gma): extra read-only
  // content folders searched for materials (';' separated), e.g. a game's
  // content folder or extracted addons. See docs/model-import.md.
  std::string source_search_folders;
  // Field Guide (editor help): hover tooltips, their delay, the first-run
  // walkthroughs and the command palette's recent list (docs/editor-guide.md).
  bool tooltips_enabled = true;
  std::string tooltip_delay = "0.50";   // seconds before a tooltip shows
  bool walkthrough_2d_done = false;     // "Don't show again" / finished
  bool walkthrough_3d_done = false;
  std::string recent_items;             // "kind\tpath\tlabel" lines, newest first
};

class SettingsStore {
 public:
  // Config directory and settings.json path under cwd.
  static std::string default_config_dir();
  static std::string default_settings_path();
  static std::string default_projects_root();

  static Settings make_defaults();

  // Loads settings.json if present; otherwise returns defaults (does not write).
  // On parse failure, returns defaults and sets error_out when non-null.
  static Settings load(std::string* error_out = nullptr);

  // Ensures config dir exists and writes settings.json. Returns false on I/O
  // failure and fills error_out when non-null.
  static bool save(const Settings& settings, std::string* error_out = nullptr);

  // Validates projects_root exists or can be created and is writable.
  static bool ensure_projects_root(const std::string& projects_root,
                                   std::string* error_out = nullptr);
};

}  // namespace editor
}  // namespace tombstone
}  // namespace ts
