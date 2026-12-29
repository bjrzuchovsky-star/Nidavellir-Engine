#pragma once

// Thin Steamworks wrapper (SDK 1.65). Built only when CMake NIDAVELLIR_STEAM
// is ON and STEAMWORKS_SDK_DIR points at the SDK. That SDK is licensed and
// must not be committed. With the option OFF every method is a no-op and
// the editor behaves as before.
//
// Clans (lobbies, invites, P2P) live in ClanDirectory.h. This class boots
// the Steam API, keeps it alive (retries, reconnect, callbacks) and exposes
// the signed-in Steam identity. The address join in the Team panel stays
// the fallback.

#include <cstdint>
#include <string>

namespace ts {
namespace tombstone {
namespace steam {

enum class SteamStatus {
  Disabled,     // NIDAVELLIR_STEAM is off
  Connecting,   // Init in progress or waiting for the Steam client
  Ready,        // SteamAPI_Init succeeded and a SteamID is available
  Unavailable,  // Steam is not running, or Init failed after retries
  Restarting,   // RestartAppIfNecessary asked this process to exit
};

class SteamService {
 public:
  static SteamService& instance();

  // True only in a NIDAVELLIR_STEAM build.
  bool enabled() const;
  // True after SteamAPI_Init succeeded this process (or a smoke stub).
  bool ready() const;

  SteamStatus status() const { return status_; }
  // Short sentence for the Login screen, Project Manager and Team panel.
  const char* status_text() const;
  const std::string& last_error() const { return last_error_; }

  // SteamAPI_RestartAppIfNecessary(3326740), then SteamAPI_Init.
  // Writes steam_appid.txt next to the exe only for a development run that
  // was not launched by Steam, and deletes that file on shutdown.
  // Returns false when Steam is relaunching this process: the caller exits 0.
  // Init failure logs and returns true so the editor still opens; tick()
  // keeps retrying.
  bool init();

  void shutdown();
  void run_callbacks();
  // Pump callbacks, notice a dropped client, and retry Init. Call every frame.
  void tick(float delta_seconds);

  // Ask tick() to try Init again immediately (Login "Retry Steam").
  void retry_now();
  // Callbacks must not tear the API down from inside SteamAPI_RunCallbacks.
  void note_session_lost(const char* why);

  // Persona name, or "" when Steam is off or not signed in.
  const char* persona() const;
  // Decimal SteamID64, or "" when not signed in.
  const std::string& steam_id() const { return steam_id_; }
  // True when a session ticket was issued for this process.
  bool has_auth_ticket() const { return auth_ticket_ != 0; }

  // Smoke seam: never talks to the Steam client and never relaunches.
  // begin_smoke() pins the backend; set_test_unavailable() / set_test_session()
  // drive the Steam-down and Steam-up login paths.
  void begin_smoke();
  void end_smoke();
  void set_test_unavailable();
  void set_test_session(std::string steam_id, std::string persona);
  void clear_test_session();
  bool test_session() const { return test_session_; }
  bool smoke_backend() const { return smoke_backend_; }

 private:
  SteamService() = default;

  bool inited_ = false;
  bool api_up_ = false;
  bool started_ = false;
  bool restarting_ = false;
  bool wrote_appid_ = false;
  bool test_session_ = false;
  bool smoke_backend_ = false;
  bool retry_asap_ = false;
  bool pending_drop_ = false;
  SteamStatus status_ = SteamStatus::Disabled;
  float retry_wait_ = 0.0f;
  float retry_interval_ = 1.0f;
  int retry_count_ = 0;
  std::uint32_t auth_ticket_ = 0;
  std::string steam_id_;
  std::string persona_;
  std::string last_error_;
  std::string status_text_;

  void write_appid_file();
  void remove_written_appid();
  bool launched_by_steam() const;
  bool try_init_api();
  void become_ready();
  void drop_session(const char* why);
  void refresh_identity();
  void request_auth_ticket();
  void cancel_auth_ticket();
  void set_status(SteamStatus status, std::string text);
};

}  // namespace steam
}  // namespace tombstone
}  // namespace ts
