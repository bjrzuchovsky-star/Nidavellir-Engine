#pragma once

#include "steam_api.h"

class ISteamNetworkingMessages {
 public:
  virtual ~ISteamNetworkingMessages() = default;
  virtual EResult SendMessageToUser(const SteamNetworkingIdentity& identityRemote, const void* pubData,
                                    uint32 cubData, int nSendFlags, int nRemoteChannel) = 0;
  virtual int ReceiveMessagesOnChannel(int nLocalChannel, SteamNetworkingMessage_t** ppOutMessages,
                                       int nMaxMessages) = 0;
  virtual bool AcceptSessionWithUser(const SteamNetworkingIdentity& identityRemote) = 0;
  virtual bool CloseSessionWithUser(const SteamNetworkingIdentity& identityRemote) = 0;
};

ISteamNetworkingMessages* SteamNetworkingMessages();

struct SteamNetworkingMessagesSessionRequest_t {
  SteamNetworkingIdentity m_identityRemote;
};
