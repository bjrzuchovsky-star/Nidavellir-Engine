#pragma once

#include "editor/screens/IScreen.h"

#include <string>

namespace ts {
namespace tombstone {
namespace editor {

// Login screen. Steam identity replaces the old username / password gate.
// When Steam is signed in, the screen authenticates as that persona and
// SteamID with no prompt. When Steam is missing, it explains why and offers
// Continue offline. Settings stays reachable via request_settings().
class LoginScreen final : public IScreen {
 public:
  explicit LoginScreen(std::string last_username = {}, bool hold_auto = false);

  AppState state() const override { return AppState::Login; }

  void on_enter() override;
  void on_exit() override;
  AppState on_update(float delta_seconds) override;

  // Steam when ready, otherwise offline with `username` (password ignored).
  bool try_login(const std::string& username, const std::string& password);

  // Smoke / local helper: Steam identity if ready, else offline.
  bool submit_dev_login();
  bool submit_offline_login();
  bool submit_steam_login();

  void request_settings();
  bool settings_requested() const { return settings_requested_; }

  const std::string& username() const { return username_; }
  const std::string& steam_id() const { return steam_id_; }
  bool offline() const { return offline_; }
  const std::string& error_message() const { return error_message_; }

 private:
  void draw_ui();
  std::string offline_name() const;

  bool authenticated_ = false;
  bool settings_requested_ = false;
  bool hold_auto_ = false;
  bool auto_attempted_ = false;
  bool offline_ = false;
  std::string username_;
  std::string steam_id_;
  std::string last_username_;
  std::string error_message_;
};

}  // namespace editor
}  // namespace tombstone
}  // namespace ts
