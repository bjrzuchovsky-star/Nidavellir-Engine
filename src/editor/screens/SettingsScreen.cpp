#include "render3d/ModelImport.h"
#include "render3d/import/SourceMaterials.h"
#include "editor/screens/SettingsScreen.h"

#include "editor/update/UpdateService.h"

#include "editor/ui/Theme.h"
#include "platform/SteamService.h"
#include "editor/ux/EditorUx.h"
#include "editor/ux/Tooltip.h"
#include "editor/scripting/ScriptComponents.h"

#include <imgui.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <iostream>

namespace ts {
namespace tombstone {
namespace editor {

namespace {

int theme_to_index(const std::string& theme) {
  if (theme == "light" || theme == "parchment") return 2;
  if (theme == "dusk" || theme == "dark") return 1;
  return 0;
}

const char* index_to_theme(int index) {
  if (index == 2) return "light";
  if (index == 1) return "dusk";
  return "forge";
}

}  // namespace

SettingsScreen::SettingsScreen(Settings settings, AppState return_state)
    : draft_(std::move(settings)), return_state_(return_state) {}

void SettingsScreen::sync_buffers_from_draft() {
  std::memset(projects_root_buf_, 0, sizeof(projects_root_buf_));
  std::memset(username_buf_, 0, sizeof(username_buf_));
  std::strncpy(projects_root_buf_, draft_.projects_root.c_str(),
               sizeof(projects_root_buf_) - 1);
  std::strncpy(username_buf_, draft_.username.c_str(),
               sizeof(username_buf_) - 1);
  std::memset(blender_buf_, 0, sizeof(blender_buf_));
  std::strncpy(blender_buf_, draft_.blender_path.c_str(), sizeof(blender_buf_) - 1);
  std::memset(source_folders_buf_, 0, sizeof(source_folders_buf_));
  std::strncpy(source_folders_buf_, draft_.source_search_folders.c_str(), sizeof(source_folders_buf_) - 1);
  theme_index_ = theme_to_index(draft_.theme);
}

void SettingsScreen::sync_draft_from_buffers() {
  draft_.projects_root = projects_root_buf_;
  draft_.username = username_buf_;
  draft_.blender_path = blender_buf_;
  draft_.source_search_folders = source_folders_buf_;
  draft_.theme = index_to_theme(theme_index_);
}

void SettingsScreen::on_enter() {
  apply_requested_ = false;
  cancel_requested_ = false;
  validation_error_.clear();
  folder_browser_.close();
  blender_browser_.close();
  blender_probed_ = false;
  source_browser_.close();
  source_probed_ = false;
  sync_buffers_from_draft();
  focus_section_ = ux::take_settings_section();  // palette "Settings > Tools" etc.
  std::cout << "[Settings] edit config\n";
}

void SettingsScreen::on_exit() {
  folder_browser_.close();
  std::cout << "[Settings] leaving\n";
}

void SettingsScreen::section_header(const char* name, const char* sub) {
  theme::SectionHeader(name, sub);
  if (!focus_section_.empty() && focus_section_ == name) {
    ImGui::SetScrollHereY(0.0f);  // palette jump lands on this section
    focused_section_ = focus_section_;
    focus_section_.clear();
  }
}

void SettingsScreen::draw_ui() {
  theme::BeginRoot("##SettingsRoot");

  const ImVec2 avail = ImGui::GetContentRegionAvail();
  const float panel_w = std::min(avail.x * 0.72f, 660.0f);
  const float panel_h = std::min(avail.y * 0.94f, 680.0f);
  ImGui::SetCursorPos(ImVec2((avail.x - panel_w) * 0.5f,
                             (avail.y - panel_h) * 0.5f));
  theme::BeginCard("##SettingsCard", panel_w, panel_h);

  theme::TitleStrip("Settings", "Set your camp");
  ImGui::TextDisabled("Ledger file: %s",
                      SettingsStore::default_settings_path().c_str());

  section_header("Territory", "where projects live");
  ImGui::SetNextItemWidth(-110.0f);
  ImGui::InputTextWithHint("##projects_root", "./TombStoneProjects",
                           projects_root_buf_, sizeof(projects_root_buf_));
  ImGui::SameLine();
  if (theme::SecondaryButton("Browse...", ImVec2(100, 0))) {
    validation_error_.clear();
    folder_browser_.open(projects_root_buf_);
  }
  theme::StatusInfo("Browse opens the in-app folder picker. Same on every OS.");

  if (folder_browser_.draw("Select projects_root folder")) {
    const std::string picked = folder_browser_.take_result();
    if (!picked.empty()) {
      set_projects_root(picked);
      std::cout << "[Settings] browsed projects_root -> " << picked << '\n';
    }
  }

  section_header("Wanderer", "account");
  {
    steam::SteamService& steam = steam::SteamService::instance();
    if (steam.ready()) {
      const char* who = steam.persona();
      ImGui::Text("Steam: %s", who && *who ? who : "signed in");
      if (!steam.steam_id().empty()) ImGui::TextDisabled("SteamID %s", steam.steam_id().c_str());
    } else {
      ImGui::TextWrapped("%s", steam.status_text());
      if (!draft_.username.empty()) {
        ImGui::TextDisabled("Last local name: %s", draft_.username.c_str());
      }
    }
    theme::StatusInfo("Steam signs you in when the engine is launched from Steam. "
                      "The old username and password are retired.");
  }

  section_header("Lamplight", "appearance");
  const char* themes[] = {"Forge  (iron + molten orange)",
                          "Dusk  (charcoal + amber)",
                          "Parchment  (warm light)"};
  ImGui::SetNextItemWidth(280.0f);
  ImGui::Combo("##theme", &theme_index_, themes, 3);
  ImGui::SameLine();
  ImGui::TextDisabled("Theme");

  section_header("Graphics", "engine default, used when a project does not name one");
  {
    const char* apis[] = {"OpenGL 3.3", "Vulkan", "Direct3D 12"};
    const char* keys[] = {"gl", "vk", "dx12"};
    int api = 0;
    if (draft_.graphics_api == "vk") api = 1;
    else if (draft_.graphics_api == "dx12") api = 2;
    ImGui::SetNextItemWidth(280.0f);
    if (ImGui::Combo("##gfx", &api, apis, 3)) draft_.graphics_api = keys[api];
    ImGui::SameLine();
    ImGui::TextDisabled("Graphics API");
#ifndef _WIN32
    if (draft_.graphics_api == "dx12") {
      theme::StatusInfo("Direct3D 12 is the Windows editor. This build will stay on OpenGL.");
    }
#endif
    theme::StatusInfo("Engine default for the next launch. A new install uses Vulkan when it starts, otherwise OpenGL. "
                      "A project can override this in Project settings. --gfx= wins over both. "
                      "If the chosen API cannot start, the editor opens on OpenGL and says why.");
  }

  section_header("Supply Run", "engine updates");
  ImGui::Checkbox("Check for updates on start", &draft_.check_updates_on_start);
  if (update::url_supported(update::kLatestReleaseUrl)) {
    theme::StatusInfo("Asks GitHub for a newer release when the Project Manager opens (at most every 6 hours).");
  } else {
    theme::StatusInfo("Update checks need the Windows editor (https); this build skips them.");
  }
  if (!draft_.update_skip_version.empty()) {
    ImGui::TextDisabled("Skipping v%s", draft_.update_skip_version.c_str());
    ImGui::SameLine();
    if (ImGui::SmallButton("Stop skipping")) draft_.update_skip_version.clear();
  }

  section_header("Tools", "outside programs");
  ImGui::SetNextItemWidth(-110.0f);
  ImGui::InputTextWithHint("Blender executable##blender", "auto (TS_BLENDER, PATH, registry, Steam...)",
                           blender_buf_, sizeof(blender_buf_));
  ImGui::SameLine();
  if (theme::SecondaryButton("Browse...##blender", ImVec2(100, 0))) {
#ifdef _WIN32
    blender_browser_.open_file(blender_buf_, {".exe"}, "Pick blender.exe");
#else
    blender_browser_.open_file(blender_buf_, {""}, "Pick the blender executable");
#endif
  }
  if (blender_browser_.draw("Select Blender executable")) {
    const std::string picked = blender_browser_.take_result();
    if (!picked.empty()) {
      std::memset(blender_buf_, 0, sizeof(blender_buf_));
      std::strncpy(blender_buf_, picked.c_str(), sizeof(blender_buf_) - 1);
    }
  }
  {
    const std::string want = blender_buf_;
    if (want.empty() && !blender_probed_) {
      // Auto-detect only (the setting itself is what is being edited).
      const std::string keep = render3d::blender_setting();
      render3d::set_blender_setting("");
      blender_found_ = render3d::find_blender("");
      render3d::set_blender_setting(keep);
      blender_probed_ = true;
    }
    const std::string found = want.empty() ? blender_found_ : std::string();
    if (!want.empty()) {
      theme::StatusInfo("Used for .blend import (TS_BLENDER, when set, still wins).");
    } else if (!found.empty()) {
      ImGui::TextDisabled("Found: %s", found.c_str());
    } else {
      theme::StatusInfo("Blender not found automatically; pick blender.exe (Steam: <library>\\steamapps\\common\\Blender).");
    }
  }

  {
    // Scripts: which outside editor "Open" uses (Inspector / Scripts panel /
    // Asset Browser). VS Code / Visual Studio buttons always pick that one.
    const ExternalEditor cur = external_editor_from_name(draft_.script_editor);
    ImGui::SetNextItemWidth(-110.0f);
    if (ImGui::BeginCombo("Open scripts in##script_editor", external_editor_label(cur))) {
      for (ExternalEditor e : {ExternalEditor::Auto, ExternalEditor::VSCode, ExternalEditor::VisualStudio,
                               ExternalEditor::Os}) {
        if (ImGui::Selectable(external_editor_label(e), e == cur)) draft_.script_editor = external_editor_name(e);
      }
      ImGui::EndCombo();
    }
    const EditorInstall& vc = find_vscode();
    const EditorInstall& vs = find_visual_studio();
    ImGui::TextDisabled("VS Code: %s", vc.found ? vc.path.c_str() : "not found");
    ImGui::TextDisabled("Visual Studio: %s", vs.found ? vs.path.c_str() : "not found");
  }

  {
    // Source engine formats (.mdl / .vtf / .vmt / .gma): read-only content
    // folders searched for materials (render3d/import/SourceMaterials.h).
    ImGui::SetNextItemWidth(-110.0f);
    ImGui::InputTextWithHint("Source content search folders##srcdirs",
                             "folders with materials/ (';' separated), e.g. ...\\GarrysMod\\garrysmod",
                             source_folders_buf_, sizeof(source_folders_buf_));
    ImGui::SameLine();
    if (theme::SecondaryButton("Add...##srcdirs", ImVec2(100, 0))) source_browser_.open(std::string());
    auto add_folder = [&](const std::string& f) {
      std::vector<std::string> list = render3d::source::split_folder_list(source_folders_buf_);
      if (std::find(list.begin(), list.end(), f) == list.end()) list.push_back(f);
      const std::string joined = render3d::source::join_folder_list(list);
      std::memset(source_folders_buf_, 0, sizeof(source_folders_buf_));
      std::strncpy(source_folders_buf_, joined.c_str(), sizeof(source_folders_buf_) - 1);
    };
    if (source_browser_.draw("Select a Source content folder")) {
      const std::string picked = source_browser_.take_result();
      if (!picked.empty()) add_folder(picked);
    }
    if (!source_probed_) {
      source_found_ = render3d::source::detect_content_folders();
      source_probed_ = true;
    }
    for (const std::string& f : source_found_) {
      const std::vector<std::string> list = render3d::source::split_folder_list(source_folders_buf_);
      if (std::find(list.begin(), list.end(), f) != list.end()) continue;
      ImGui::TextDisabled("Found: %s", f.c_str());
      ImGui::SameLine();
      ImGui::PushID(f.c_str());
      if (ImGui::SmallButton("Add")) add_folder(f);
      ImGui::PopID();
    }
    theme::StatusInfo("Source engine formats (.mdl/.vtf/.vmt/.gma): materials are looked up here after the model's "
                      "own folders and the realm. Only read, never copied. Import only content you have the rights to.");
  }

  section_header("Field Guide", "tooltips + walkthroughs");
  ImGui::Checkbox("Show tooltips##ux_tips", &draft_.tooltips_enabled);
  ux::SetTooltip("Hover help on buttons, fields and menus. Turn it off once you know the trail.");
  {
    float delay = std::strtof(draft_.tooltip_delay.c_str(), nullptr);
    ImGui::BeginDisabled(!draft_.tooltips_enabled);
    ImGui::SetNextItemWidth(200.0f);
    if (ImGui::SliderFloat("Tooltip delay##ux_delay", &delay, 0.0f, 3.0f, "%.2f s")) {
      draft_.tooltip_delay = ux::format_delay(delay);
    }
    ux::SetTooltip("How long to hover before a tooltip shows, in seconds (0 = straight away).");
    ImGui::EndDisabled();
  }
  if (theme::SecondaryButton("Show walkthroughs again##ux_walk", ImVec2(220, 0))) {
    draft_.walkthrough_2d_done = false;
    draft_.walkthrough_3d_done = false;
  }
  ux::SetTooltip("The 2D and 3D tours run again next time each editor opens.\n"
                 "You can also start one any time from Help > Walkthrough.");
  ImGui::SameLine();
  ImGui::TextDisabled("%s", (draft_.walkthrough_2d_done || draft_.walkthrough_3d_done)
                                 ? "(seen)" : "(will run on next editor open)");
  theme::StatusInfo("Ctrl+Shift+P in an editor opens the command palette: every menu action, panel and setting.");

  if (!draft_.last_project_path.empty()) {
    section_header("Trail", "last session");
    ImGui::TextDisabled("Last project: %s", draft_.last_project_path.c_str());
  }

  if (!validation_error_.empty()) {
    ImGui::Spacing();
    theme::StatusError(validation_error_.c_str());
  }

  ImGui::Dummy(ImVec2(0, 10.0f));
  theme::Divider();
  if (theme::PrimaryButton("Save & Apply", ImVec2(160, 34.0f))) {
    request_apply();
  }
  ImGui::SameLine();
  if (theme::SecondaryButton("Cancel", ImVec2(120, 34.0f))) {
    request_cancel();
  }

  theme::EndCard();
  theme::EndRoot();
}

AppState SettingsScreen::on_update(float /*delta_seconds*/) {
  if (ImGui::GetCurrentContext() != nullptr) {
    draw_ui();
  }
  if (apply_requested_ || cancel_requested_) {
    return return_state_;
  }
  return AppState::Settings;
}

void SettingsScreen::set_projects_root(std::string path) {
  draft_.projects_root = std::move(path);
  std::memset(projects_root_buf_, 0, sizeof(projects_root_buf_));
  std::strncpy(projects_root_buf_, draft_.projects_root.c_str(),
               sizeof(projects_root_buf_) - 1);
}

void SettingsScreen::set_username(std::string username) {
  draft_.username = std::move(username);
  std::memset(username_buf_, 0, sizeof(username_buf_));
  std::strncpy(username_buf_, draft_.username.c_str(),
               sizeof(username_buf_) - 1);
}

void SettingsScreen::set_auto_login_dev(bool enabled) {
  draft_.auto_login_dev = enabled;
}

void SettingsScreen::set_theme(std::string theme) {
  draft_.theme = std::move(theme);
  theme_index_ = theme_to_index(draft_.theme);
}

void SettingsScreen::request_apply() {
  sync_draft_from_buffers();
  validation_error_.clear();

  if (draft_.projects_root.empty()) {
    validation_error_ =
        "Territory can't be blank. Try ./TombStoneProjects.";
    apply_requested_ = false;
    return;
  }

  apply_requested_ = true;
  cancel_requested_ = false;
  std::cout << "[Settings] apply requested\n";
}

void SettingsScreen::request_cancel() {
  cancel_requested_ = true;
  apply_requested_ = false;
  validation_error_.clear();
  std::cout << "[Settings] cancel requested\n";
}

void SettingsScreen::clear_apply_request() {
  apply_requested_ = false;
}

void SettingsScreen::set_validation_error(std::string message) {
  validation_error_ = std::move(message);
}

}  // namespace editor
}  // namespace tombstone
}  // namespace ts
