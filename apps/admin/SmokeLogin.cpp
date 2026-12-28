#include "SmokeLogin.h"

#include "editor/AppFlow.h"
#include "editor/AppState.h"
#include "editor/screens/LoginScreen.h"
#include "editor/settings/Settings.h"
#include "platform/SteamService.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

namespace ts {
namespace tombstone {

namespace {

namespace fs = std::filesystem;
namespace ed = editor;

int fails = 0;

void expect(bool ok, const std::string& what) {
  if (!ok) {
    std::cerr << "[smoke-login] FAIL: " << what << '\n';
    ++fails;
  }
}

struct SettingsBackup {
  std::string path = ed::SettingsStore::default_settings_path();
  bool had = false;
  std::string text;
  SettingsBackup() {
    std::ifstream in(path, std::ios::binary);
    if (in) {
      had = true;
      std::stringstream ss;
      ss << in.rdbuf();
      text = ss.str();
    }
  }
  ~SettingsBackup() {
    std::error_code ec;
    if (had) {
      std::ofstream out(path, std::ios::binary | std::ios::trunc);
      out << text;
    } else {
      fs::remove(path, ec);
    }
  }
};

void tick_until_login_or_pm(ed::AppFlow& flow) {
  constexpr float kDt = 1.0f / 60.0f;
  for (int i = 0; i < 200 && flow.current_state() == ed::AppState::Loading; ++i) {
    flow.tick(kDt);
  }
}

}  // namespace

int run_login_smoke() {
  fails = 0;
  SettingsBackup keep;
  steam::SteamService& svc = steam::SteamService::instance();
  svc.clear_test_session();
  svc.shutdown();

  expect(!svc.ready(), "Steam starts unavailable without a client or stub");
  svc.init();
  expect(!svc.ready(), "Init without Steamworks or a client stays signed out");
  expect(svc.status() == steam::SteamStatus::Disabled ||
             svc.status() == steam::SteamStatus::Unavailable ||
             svc.status() == steam::SteamStatus::Connecting,
         "status is disabled, connecting, or unavailable");
  expect(svc.status_text() && *svc.status_text(), "status text is set for the UI");
  svc.retry_now();
  svc.tick(0.0f);
  expect(!svc.ready(), "retry without Steam stays signed out");

  {
    ed::LoginScreen login("OldWanderer", false);
    login.on_enter();
    expect(!login.try_login("", "secret"), "empty name is rejected when Steam is down");
    expect(!login.username().empty() || !login.error_message().empty(),
           "failed login leaves a name or an error");
    expect(login.submit_offline_login(), "offline continue works");
    expect(login.offline(), "offline session is marked offline");
    expect(login.username() == "OldWanderer", "offline keeps the migrated local name");
    expect(login.steam_id().empty(), "offline session has no SteamID");
    login.on_exit();
  }

  {
    ed::Settings seed = ed::SettingsStore::make_defaults();
    seed.username = "LedgerName";
    seed.auto_login_dev = true;  // retired flag must not skip the gate
    ed::SettingsStore::save(seed);

    ed::AppFlow flow;
    flow.start();
    tick_until_login_or_pm(flow);
    expect(flow.current_state() == ed::AppState::Login,
           "without Steam the editor stops on Login");
    expect(flow.open_settings_from_login(), "Settings still opens from Login");
    expect(flow.cancel_settings() && flow.current_state() == ed::AppState::Login,
           "cancel Settings returns to Login");
    expect(!flow.try_login("", "x"), "password login is gone");
    expect(flow.current_state() == ed::AppState::Login, "failed login stays on Login");
    expect(flow.submit_dev_login(), "offline continue reaches the Project Manager");
    expect(flow.current_state() == ed::AppState::ProjectManager,
           "Project Manager after offline login");
    expect(flow.logout() && flow.current_state() == ed::AppState::Login,
           "Log Out returns to Login");
    flow.request_quit();
  }

  {
    svc.set_test_session("76561198000000000", "Brynhild");
    expect(svc.ready(), "stub Steam session is ready");
    expect(std::string(svc.persona()) == "Brynhild", "stub persona");
    expect(svc.steam_id() == "76561198000000000", "stub SteamID");

    ed::LoginScreen login({}, false);
    login.on_enter();
    expect(login.submit_steam_login(), "Steam stub signs in");
    expect(login.username() == "Brynhild", "Steam stub uses the persona");
    expect(login.steam_id() == "76561198000000000", "Steam stub keeps the SteamID");
    expect(!login.offline(), "Steam stub is not offline");
    login.on_exit();

    ed::AppFlow flow;
    flow.start();
    tick_until_login_or_pm(flow);
    // Auto-login runs on the Login tick.
    for (int i = 0; i < 8 && flow.current_state() == ed::AppState::Login; ++i) {
      flow.tick(1.0f / 60.0f);
    }
    expect(flow.current_state() == ed::AppState::ProjectManager,
           "stub Steam auto-login skips the password gate");
    expect(flow.settings().username == "Brynhild",
           "Steam persona is stored as the last Wanderer name");
    expect(flow.logout() && flow.current_state() == ed::AppState::Login,
           "Log Out holds on Login even when Steam is ready");
    flow.tick(1.0f / 60.0f);
    expect(flow.current_state() == ed::AppState::Login,
           "held Login does not bounce straight back in");
    expect(flow.submit_dev_login(), "Continue after Log Out uses the Steam stub");
    expect(flow.current_state() == ed::AppState::ProjectManager,
           "Continue after Log Out reaches the Project Manager");
    flow.request_quit();
    svc.clear_test_session();
  }

  svc.shutdown();
  if (fails) {
    std::cerr << "[smoke-login] " << fails << " check(s) failed\n";
    return 1;
  }
  std::cout << "[smoke-login] Steam unavailable, offline continue, and stub sign-in passed\n";
  return 0;
}

}  // namespace tombstone
}  // namespace ts
