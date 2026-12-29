#include "platform/SteamService.h"

#include "core/AppPaths.h"
#include "core/Brand.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>

#if defined(NIDAVELLIR_STEAM)
#include <steam/steam_api.h>
#endif

namespace ts {
namespace tombstone {
namespace steam {

namespace fs = std::filesystem;

namespace {

constexpr float kRetryStart = 1.0f;
constexpr float kRetryMax = 8.0f;
constexpr int kRetriesBeforeUnavailable = 3;

bool env_set(const char* name) {
  const char* v = std::getenv(name);
  return v && *v;
}

}  // namespace

#if defined(NIDAVELLIR_STEAM)
namespace {

class SteamWatch {
 public:
  explicit SteamWatch(SteamService* owner)
      : owner_(owner),
        ipc_(this, &SteamWatch::on_ipc),
        shutdown_(this, &SteamWatch::on_shutdown),
        disconnected_(this, &SteamWatch::on_disconnected),
        connected_(this, &SteamWatch::on_connected) {}

 private:
  // SDK 1.65 isteamuser.h names this IPCFailure_t (not SteamIPCFailure_t).
  void on_ipc(IPCFailure_t* p) {
    const int kind = p ? static_cast<int>(p->m_eFailureType) : -1;
    std::cerr << "[steam] IPC failure (" << kind << "); will reconnect\n";
    if (owner_) owner_->note_session_lost("Steam IPC failed.");
  }
  void on_shutdown(SteamShutdown_t*) {
    std::cerr << "[steam] Steam client is shutting down; will reconnect\n";
    if (owner_) owner_->note_session_lost("Steam client shut down.");
  }
  void on_disconnected(SteamServersDisconnected_t* p) {
    const int reason = p ? static_cast<int>(p->m_eResult) : -1;
    std::cerr << "[steam] disconnected from Steam servers (result " << reason << ")\n";
  }
  void on_connected(SteamServersConnected_t*) {
    std::cout << "[steam] connected to Steam servers\n";
  }

  SteamService* owner_ = nullptr;
  CCallback<SteamWatch, IPCFailure_t> ipc_;
  CCallback<SteamWatch, SteamShutdown_t> shutdown_;
  CCallback<SteamWatch, SteamServersDisconnected_t> disconnected_;
  CCallback<SteamWatch, SteamServersConnected_t> connected_;
};

std::unique_ptr<SteamWatch> g_watch;

}  // namespace
#endif

SteamService& SteamService::instance() {
  static SteamService s;
  return s;
}

bool SteamService::enabled() const {
#if defined(NIDAVELLIR_STEAM)
  return true;
#else
  return false;
#endif
}

bool SteamService::ready() const {
  if (smoke_backend_) return test_session_;
  return (inited_ && status_ == SteamStatus::Ready) || test_session_;
}

const char* SteamService::status_text() const {
  return status_text_.empty() ? "Steam is idle." : status_text_.c_str();
}

const char* SteamService::persona() const {
  if (!persona_.empty()) return persona_.c_str();
  return "";
}

bool SteamService::launched_by_steam() const {
  return env_set("SteamAppId") || env_set("SteamGameId") || env_set("SteamOverlayGameId");
}

void SteamService::set_status(SteamStatus status, std::string text) {
  status_ = status;
  status_text_ = std::move(text);
}

void SteamService::write_appid_file() {
#if defined(NIDAVELLIR_STEAM)
  if (launched_by_steam()) return;
  const std::string dir = core::executable_dir();
  if (dir.empty()) return;
  const fs::path file = fs::path(dir) / "steam_appid.txt";
  std::error_code ec;
  if (fs::exists(file, ec)) return;
  std::ofstream out(file);
  if (!out) {
    std::cerr << "[steam] could not write steam_appid.txt next to the editor "
                 "(development runs need it when Steam did not launch the exe)\n";
    return;
  }
  out << brand::kSteamAppId << '\n';
  wrote_appid_ = true;
  std::cout << "[steam] wrote steam_appid.txt for this development run\n";
#else
  (void)this;
#endif
}

void SteamService::remove_written_appid() {
  if (!wrote_appid_) return;
  const std::string dir = core::executable_dir();
  if (dir.empty()) return;
  std::error_code ec;
  fs::remove(fs::path(dir) / "steam_appid.txt", ec);
  wrote_appid_ = false;
}

void SteamService::refresh_identity() {
  steam_id_.clear();
  persona_.clear();
#if defined(NIDAVELLIR_STEAM)
  if (!api_up_) return;
  if (SteamUser()) {
    const CSteamID id = SteamUser()->GetSteamID();
    if (id.IsValid()) steam_id_ = std::to_string(id.ConvertToUint64());
  }
  if (SteamFriends()) {
    const char* name = SteamFriends()->GetPersonaName();
    if (name && *name) persona_ = name;
  }
  if (persona_.empty() && !steam_id_.empty()) persona_ = steam_id_;
#endif
}

void SteamService::request_auth_ticket() {
  cancel_auth_ticket();
#if defined(NIDAVELLIR_STEAM)
  if (!api_up_ || !SteamUser()) return;
  unsigned char ticket[1024];
  std::uint32_t size = 0;
  const HAuthTicket handle =
      SteamUser()->GetAuthSessionTicket(ticket, static_cast<int>(sizeof(ticket)), &size, nullptr);
  if (handle == k_HAuthTicketInvalid || size == 0) {
    std::cerr << "[steam] GetAuthSessionTicket failed; identity is SteamID only\n";
    return;
  }
  auth_ticket_ = handle;
  std::cout << "[steam] session ticket issued (" << size << " bytes)\n";
#endif
}

void SteamService::cancel_auth_ticket() {
#if defined(NIDAVELLIR_STEAM)
  if (auth_ticket_ != 0 && SteamUser()) {
    SteamUser()->CancelAuthTicket(auth_ticket_);
  }
#endif
  auth_ticket_ = 0;
}

void SteamService::become_ready() {
  if (status_ == SteamStatus::Ready && inited_) return;
  inited_ = true;
  api_up_ = true;
  retry_count_ = 0;
  retry_interval_ = kRetryStart;
  retry_wait_ = 0.0f;
  retry_asap_ = false;
  last_error_.clear();
  refresh_identity();
  request_auth_ticket();
#if defined(NIDAVELLIR_STEAM)
  g_watch = std::make_unique<SteamWatch>(this);
#endif
  std::string text = "Signed in with Steam";
  if (!persona_.empty()) {
    text += " as ";
    text += persona_;
  }
  set_status(SteamStatus::Ready, std::move(text));
  std::cout << "[steam] " << status_text_;
  if (!steam_id_.empty()) std::cout << " (SteamID " << steam_id_ << ")";
  std::cout << '\n';
}

void SteamService::drop_session(const char* why) {
#if defined(NIDAVELLIR_STEAM)
  g_watch.reset();
  cancel_auth_ticket();
  if (api_up_) {
    SteamAPI_Shutdown();
  }
#else
  (void)why;
#endif
  inited_ = false;
  api_up_ = false;
  pending_drop_ = false;
  steam_id_.clear();
  persona_.clear();
  last_error_ = why ? why : "Steam session ended.";
  set_status(SteamStatus::Connecting, "Reconnecting to Steam...");
  retry_asap_ = true;
  std::cerr << "[steam] " << last_error_ << '\n';
}

bool SteamService::try_init_api() {
#if defined(NIDAVELLIR_STEAM)
  if (api_up_) return inited_;

  SteamErrMsg err{};
  const ESteamAPIInitResult result = SteamAPI_InitEx(&err);
  if (result != k_ESteamAPIInitResult_OK) {
    last_error_ = err[0] ? err : "SteamAPI_InitEx failed.";
    ++retry_count_;
    std::cerr << "[steam] Init failed (attempt " << retry_count_ << "): " << last_error_ << '\n';
    if (retry_count_ >= kRetriesBeforeUnavailable) {
      set_status(SteamStatus::Unavailable,
                 "Steam is not running. Start the Steam client, then Retry Steam, "
                 "or continue offline.");
    } else {
      set_status(SteamStatus::Connecting, "Connecting to Steam...");
    }
    retry_interval_ = retry_interval_ * 2.0f;
    if (retry_interval_ > kRetryMax) retry_interval_ = kRetryMax;
    retry_wait_ = retry_interval_;
    return false;
  }

  if (SteamUser() && !SteamUser()->BLoggedOn()) {
    std::cout << "[steam] API up; waiting for the Steam user to finish signing in\n";
    set_status(SteamStatus::Connecting, "Waiting for Steam to finish signing in...");
    // Keep the API up and poll BLoggedOn from tick(). ready() stays false.
    api_up_ = true;
    inited_ = false;
    return true;
  }

  become_ready();
  return true;
#else
  return false;
#endif
}

bool SteamService::init() {
  started_ = true;
  retry_count_ = 0;
  retry_interval_ = kRetryStart;
  retry_wait_ = 0.0f;
  last_error_.clear();

  if (smoke_backend_) {
    if (test_session_) {
      set_status(SteamStatus::Ready, "Signed in with Steam as " + persona_);
    } else {
      set_test_unavailable();
    }
    return true;
  }

  if (test_session_) {
    inited_ = false;
    set_status(SteamStatus::Ready, "Signed in with Steam as " + persona_);
    return true;
  }

#if defined(NIDAVELLIR_STEAM)
  set_status(SteamStatus::Connecting, "Connecting to Steam...");
  std::cout << "[steam] boot app " << brand::kSteamAppId
            << (launched_by_steam() ? " (launched by Steam)" : " (not launched by Steam)") << '\n';

  // RestartAppIfNecessary must run before steam_appid.txt exists. Writing that
  // file first made later Explorer launches skip the Steam relaunch, so the
  // overlay and identity were inconsistent.
  if (!launched_by_steam() && SteamAPI_RestartAppIfNecessary(brand::kSteamAppId)) {
    restarting_ = true;
    set_status(SteamStatus::Restarting, "Restarting through Steam...");
    std::cout << "[steam] restarting through Steam (app " << brand::kSteamAppId << ")\n";
    return false;
  }

  write_appid_file();
  try_init_api();
  return true;
#else
  set_status(SteamStatus::Disabled,
             "This build is not linked with Steamworks. Continue offline for local work.");
  last_error_ = "NIDAVELLIR_STEAM is off.";
  std::cout << "[steam] Steamworks is not linked in this build\n";
  return true;
#endif
}

void SteamService::shutdown() {
#if defined(NIDAVELLIR_STEAM)
  g_watch.reset();
  cancel_auth_ticket();
  if (api_up_) {
    SteamAPI_Shutdown();
  }
#endif
  inited_ = false;
  api_up_ = false;
  started_ = false;
  restarting_ = false;
  steam_id_.clear();
  if (!test_session_) persona_.clear();
  remove_written_appid();
}

void SteamService::run_callbacks() { tick(1.0f / 60.0f); }

void SteamService::tick(float delta_seconds) {
  if (smoke_backend_) {
    if (test_session_) {
      set_status(SteamStatus::Ready, "Signed in with Steam as " + persona_);
    }
    return;
  }
  if (test_session_) {
    set_status(SteamStatus::Ready, "Signed in with Steam as " + persona_);
    return;
  }
  if (!started_ || restarting_) return;

#if defined(NIDAVELLIR_STEAM)
  if (pending_drop_) {
    pending_drop_ = false;
    drop_session(last_error_.empty() ? "Steam session ended." : last_error_.c_str());
  }

  if (api_up_) {
    SteamAPI_RunCallbacks();
    if (pending_drop_) {
      pending_drop_ = false;
      drop_session(last_error_.empty() ? "Steam session ended." : last_error_.c_str());
      return;
    }
    if (status_ != SteamStatus::Ready) {
      if (SteamUser() && SteamUser()->BLoggedOn()) {
        become_ready();
      }
      return;
    }
    refresh_identity();
    if (SteamUser() && !SteamUser()->BLoggedOn()) {
      drop_session("Steam user signed out.");
    }
    return;
  }

  if (retry_asap_) {
    retry_asap_ = false;
    retry_wait_ = 0.0f;
  } else {
    retry_wait_ -= delta_seconds > 0.0f ? delta_seconds : 0.0f;
    if (retry_wait_ > 0.0f) return;
  }
  try_init_api();
#else
  (void)delta_seconds;
  if (status_ == SteamStatus::Disabled) {
    set_status(SteamStatus::Disabled,
               "This build is not linked with Steamworks. Continue offline for local work.");
  }
#endif
}

void SteamService::note_session_lost(const char* why) {
  last_error_ = why ? why : "Steam session ended.";
  pending_drop_ = true;
}

void SteamService::retry_now() {
  retry_asap_ = true;
  retry_wait_ = 0.0f;
  if (api_up_ && status_ != SteamStatus::Ready) return;
  if (api_up_) {
    drop_session("Steam connection lost.");
  } else {
    set_status(enabled() ? SteamStatus::Connecting : SteamStatus::Disabled,
               enabled() ? "Connecting to Steam..."
                         : "This build is not linked with Steamworks. Continue offline for local work.");
  }
}

void SteamService::begin_smoke() {
  smoke_backend_ = true;
  started_ = false;
  restarting_ = false;
  inited_ = false;
  api_up_ = false;
  set_test_unavailable();
}

void SteamService::end_smoke() {
  smoke_backend_ = false;
  test_session_ = false;
  steam_id_.clear();
  persona_.clear();
  if (enabled()) {
    set_status(SteamStatus::Unavailable,
               "Steam is not running. Start the Steam client, then Retry Steam, "
               "or continue offline.");
  } else {
    set_status(SteamStatus::Disabled,
               "This build is not linked with Steamworks. Continue offline for local work.");
  }
}

void SteamService::set_test_unavailable() {
  test_session_ = false;
  inited_ = false;
  steam_id_.clear();
  persona_.clear();
  last_error_ = "Steam smoke stub: client unavailable.";
  set_status(SteamStatus::Unavailable,
             "Steam is not running. Start the Steam client, then Retry Steam, "
             "or continue offline.");
  std::cout << "[steam] smoke stub: Steam unavailable\n";
}

void SteamService::set_test_session(std::string steam_id, std::string persona) {
  test_session_ = true;
  inited_ = false;
  steam_id_ = std::move(steam_id);
  persona_ = std::move(persona);
  last_error_.clear();
  set_status(SteamStatus::Ready, "Signed in with Steam as " + persona_);
  std::cout << "[steam] test session as " << persona_ << " (" << steam_id_ << ")\n";
}

void SteamService::clear_test_session() {
  if (!test_session_ && !smoke_backend_) return;
  test_session_ = false;
  steam_id_.clear();
  persona_.clear();
  if (smoke_backend_) {
    set_test_unavailable();
    return;
  }
  if (enabled()) {
    set_status(inited_ ? SteamStatus::Ready : SteamStatus::Unavailable, status_text_);
  } else {
    set_status(SteamStatus::Disabled,
               "This build is not linked with Steamworks. Continue offline for local work.");
  }
}

}  // namespace steam
}  // namespace tombstone
}  // namespace ts
