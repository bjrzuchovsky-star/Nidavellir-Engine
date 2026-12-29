// Pulls the Steam types the editor uses so a wrong callback name fails here.
#include "steam/steam_api.h"
#include "steam/isteamnetworkingmessages.h"

int main() {
  IPCFailure_t ipc{};
  ipc.m_eFailureType = IPCFailure_t::k_EFailurePipeFail;
  SteamShutdown_t shutdown{};
  SteamServersDisconnected_t disc{};
  disc.m_eResult = k_EResultOK;
  SteamErrMsg err{};
  (void)SteamAPI_InitEx(&err);
  (void)SteamAPI_RestartAppIfNecessary(3326740);
  SteamNetworkingIdentity ident;
  ident.SetSteamID64(1);
  (void)ident.GetSteamID64();
  (void)k_HAuthTicketInvalid;
  (void)shutdown;
  return ipc.m_eFailureType == IPCFailure_t::k_EFailurePipeFail ? 0 : 1;
}
