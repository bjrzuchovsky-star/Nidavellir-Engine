// Link stubs so the compile check can finish without steam_api64.
// CI only needs this to type-check our Steam TUs against SDK 1.65 names.

#include "steam/steam_api.h"
#include "steam/isteamnetworkingmessages.h"

ISteamUser* SteamUser() { return nullptr; }
ISteamFriends* SteamFriends() { return nullptr; }
ISteamUtils* SteamUtils() { return nullptr; }
ISteamMatchmaking* SteamMatchmaking() { return nullptr; }
ISteamNetworkingMessages* SteamNetworkingMessages() { return nullptr; }

ESteamAPIInitResult SteamAPI_InitEx(SteamErrMsg* pOutErrMsg) {
  if (pOutErrMsg) (*pOutErrMsg)[0] = '\0';
  return k_ESteamAPIInitResult_NoSteamClient;
}
bool SteamAPI_RestartAppIfNecessary(uint32) { return false; }
void SteamAPI_Shutdown() {}
void SteamAPI_RunCallbacks() {}
