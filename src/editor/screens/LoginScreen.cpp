#include "editor/screens/LoginScreen.h"
#include "editor/ux/Tooltip.h"

#include "editor/ui/Brand.h"
#include "editor/ui/Theme.h"
#include "platform/SteamService.h"

#include <imgui.h>

#include <algorithm>
#include <cstdlib>
#include <iostream>

namespace ts {
namespace tombstone {
namespace editor {

LoginScreen::LoginScreen(std::string last_username, bool hold_auto)
    : hold_auto_(hold_auto), last_username_(std::move(last_username)) {}

void LoginScreen::on_enter() {
  authenticated_ = false;
  settings_requested_ = false;
  auto_attempted_ = false;
  offline_ = false;
  username_ = last_username_;
  steam_id_.clear();
  error_message_.clear();
  std::cout << "[Login] Steam identity, offline continue, or Settings\n";
}

void LoginScreen::on_exit() {
  if (authenticated_) {
    std::cout << "[Login] authenticated as \"" << username_ << "\""
              << (offline_ ? " (offline)" : "") << '\n';
  }
}

std::string LoginScreen::offline_name() const {
  if (!last_username_.empty()) return last_username_;
  const char* u = std::getenv("USERNAME");
  if (!u || !*u) u = std::getenv("USER");
  if (u && *u) return u;
  return "Wanderer";
}

void LoginScreen::draw_ui() {
  theme::BeginRoot("##LoginRoot");

  const ImVec2 avail = ImGui::GetContentRegionAvail();
  const float panel_w = 460.0f;
  const float panel_h = 420.0f;
  ImGui::SetCursorPos(ImVec2(std::max(0.0f, (avail.x - panel_w) * 0.5f),
                             std::max(0.0f, (avail.y - panel_h) * 0.5f)));
  theme::BeginCard("LoginPanel", panel_w, panel_h);

  const float inner_w = ImGui::GetContentRegionAvail().x;
  theme::BrandBlock(brand::kAdminTitle, "Sign the ledger.", inner_w);
  ImGui::Dummy(ImVec2(0, 6.0f));
  theme::SectionHeader("Steam", "who goes there");

  steam::SteamService& steam = steam::SteamService::instance();
  const bool ready = steam.ready();
  if (ready) {
    const char* who = steam.persona();
    ImGui::Text("Signed in as %s", who && *who ? who : "Steam user");
    if (!steam.steam_id().empty()) {
      ImGui::TextDisabled("SteamID %s", steam.steam_id().c_str());
    }
    theme::StatusSuccess(steam.status_text());
  } else if (steam.status() == steam::SteamStatus::Connecting) {
    theme::StatusInfo(steam.status_text());
  } else {
    theme::StatusWarn(steam.status_text());
    if (!steam.last_error().empty() && steam.enabled()) {
      ImGui::TextWrapped("%s", steam.last_error().c_str());
    }
  }

  if (!error_message_.empty()) {
    ImGui::Spacing();
    theme::StatusError(error_message_.c_str());
  }

  ImGui::Dummy(ImVec2(0, 8.0f));
  if (ready) {
    if (theme::PrimaryButton("Continue", ImVec2(-1, 34.0f))) {
      submit_steam_login();
    }
    if (ImGui::IsItemHovered()) {
      ux::SetTooltip("Enter the forge as the Steam account that launched the engine.");
    }
  } else {
    if (theme::PrimaryButton("Continue offline", ImVec2(-1, 34.0f))) {
      submit_offline_login();
    }
    if (ImGui::IsItemHovered()) {
      ux::SetTooltip("Work locally without Steam. Clan sessions need Steam.");
    }
  }

  const float half_w = (inner_w - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
  if (theme::CopperButton("Retry Steam", ImVec2(half_w, 30.0f))) {
    steam.retry_now();
    steam.tick(0.0f);
    error_message_.clear();
  }
  if (ImGui::IsItemHovered()) {
    ux::SetTooltip("Try the Steam client again. Start Steam first if it is closed.");
  }
  ImGui::SameLine();
  if (theme::SecondaryButton("Settings", ImVec2(half_w, 30.0f))) {
    request_settings();
  }

  ImGui::Dummy(ImVec2(0, 8.0f));
  theme::StatusInfo(
      "A Steam launch signs you in automatically. "
      "Username and password are no longer used.");

  theme::EndCard();
  theme::EndRoot();
}

AppState LoginScreen::on_update(float delta_seconds) {
  steam::SteamService& steam = steam::SteamService::instance();
  if (steam.enabled() || steam.test_session() || steam.smoke_backend()) steam.tick(delta_seconds);

  if (!hold_auto_ && !auto_attempted_ && !authenticated_ && !settings_requested_ &&
      steam.ready()) {
    auto_attempted_ = true;
    submit_steam_login();
  }

  if (ImGui::GetCurrentContext() != nullptr) {
    draw_ui();
  }

  if (authenticated_) {
    return AppState::ProjectManager;
  }
  if (settings_requested_) {
    return AppState::Settings;
  }
  return AppState::Login;
}

bool LoginScreen::try_login(const std::string& username,
                            const std::string& /*password*/) {
  if (steam::SteamService::instance().ready()) return submit_steam_login();
  if (username.empty()) {
    error_message_ = "Steam is not signed in. Continue offline, or start Steam.";
    std::cout << "[Login] rejected: " << error_message_ << '\n';
    return false;
  }
  last_username_ = username;
  return submit_offline_login();
}

bool LoginScreen::submit_dev_login() {
  if (steam::SteamService::instance().ready()) return submit_steam_login();
  return submit_offline_login();
}

bool LoginScreen::submit_steam_login() {
  steam::SteamService& steam = steam::SteamService::instance();
  if (!steam.ready()) {
    error_message_ = steam.status_text();
    std::cout << "[Login] Steam login failed: " << error_message_ << '\n';
    return false;
  }
  const char* who = steam.persona();
  username_ = (who && *who) ? who : steam.steam_id();
  if (username_.empty()) username_ = "Wanderer";
  steam_id_ = steam.steam_id();
  offline_ = false;
  authenticated_ = true;
  settings_requested_ = false;
  hold_auto_ = false;
  error_message_.clear();
  std::cout << "[Login] Steam sign-in as \"" << username_ << "\" (" << steam_id_ << ")\n";
  return true;
}

bool LoginScreen::submit_offline_login() {
  username_ = offline_name();
  steam_id_.clear();
  offline_ = true;
  authenticated_ = true;
  settings_requested_ = false;
  hold_auto_ = false;
  error_message_.clear();
  std::cout << "[Login] offline session as \"" << username_ << "\"\n";
  return true;
}

void LoginScreen::request_settings() {
  settings_requested_ = true;
  std::cout << "[Login] Settings requested\n";
}

}  // namespace editor
}  // namespace tombstone
}  // namespace ts
