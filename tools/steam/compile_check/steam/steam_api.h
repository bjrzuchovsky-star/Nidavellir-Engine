#pragma once

// Compile-only stand-in for the Steamworks SDK headers. This is not the SDK
// and must not be shipped. CI uses it to type-check SteamService.cpp,
// ClanSteam.cpp and SteamTransport.cpp without committing Valve's headers.
// Names and signatures match Steamworks SDK 1.65 public headers
// (isteamuser.h IPCFailure_t, steam_api.h SteamAPI_InitEx, and the rest).

#include <cstdint>

using uint8 = std::uint8_t;
using uint32 = std::uint32_t;
using uint64 = std::uint64_t;
using int32 = std::int32_t;

using HAuthTicket = uint32;
inline constexpr HAuthTicket k_HAuthTicketInvalid = 0;
using SteamAPICall_t = uint64;
inline constexpr int k_cchMaxSteamErrMsg = 1024;
using SteamErrMsg = char[k_cchMaxSteamErrMsg];

enum EResult { k_EResultOK = 1 };
enum ESteamAPIInitResult {
  k_ESteamAPIInitResult_OK = 0,
  k_ESteamAPIInitResult_FailedGeneric = 1,
  k_ESteamAPIInitResult_NoSteamClient = 2,
  k_ESteamAPIInitResult_VersionMismatch = 3,
};
enum ELobbyType { k_ELobbyTypePrivate = 0, k_ELobbyTypeFriendsOnly = 1 };
enum { k_EFriendFlagImmediate = 0x04 };
enum { k_EChatRoomEnterResponseSuccess = 1 };
inline constexpr int k_nSteamNetworkingSend_Unreliable = 0;
inline constexpr int k_nSteamNetworkingSend_Reliable = 8;

class CSteamID {
 public:
  CSteamID() = default;
  explicit CSteamID(uint64 id) : id_(id) {}
  uint64 ConvertToUint64() const { return id_; }
  bool IsValid() const { return id_ != 0; }
  bool operator==(const CSteamID& o) const { return id_ == o.id_; }
  bool operator!=(const CSteamID& o) const { return id_ != o.id_; }

 private:
  uint64 id_ = 0;
};

class CGameID {
 public:
  uint32 AppID() const { return 0; }
};

struct FriendGameInfo_t {
  CGameID m_gameID;
  CSteamID m_steamIDLobby;
};

struct SteamNetworkingIdentity {
  void SetSteamID64(uint64 steamID) { id_ = steamID; }
  uint64 GetSteamID64() const { return id_; }

 private:
  uint64 id_ = 0;
};

struct SteamNetworkingMessage_t {
  void* m_pData = nullptr;
  int m_cbSize = 0;
  SteamNetworkingIdentity m_identityPeer;
  void Release() {}
};

class ISteamUser {
 public:
  virtual ~ISteamUser() = default;
  virtual bool BLoggedOn() = 0;
  virtual CSteamID GetSteamID() = 0;
  virtual HAuthTicket GetAuthSessionTicket(void* pTicket, int cbMaxTicket, uint32* pcbTicket,
                                           const SteamNetworkingIdentity* pSteamNetworkingIdentity) = 0;
  virtual void CancelAuthTicket(HAuthTicket hAuthTicket) = 0;
};

class ISteamFriends {
 public:
  virtual ~ISteamFriends() = default;
  virtual const char* GetPersonaName() = 0;
  virtual int GetFriendCount(int iFriendFlags) = 0;
  virtual CSteamID GetFriendByIndex(int iFriend, int iFriendFlags) = 0;
  virtual const char* GetFriendPersonaName(CSteamID steamIDFriend) = 0;
  virtual bool GetFriendGamePlayed(CSteamID steamIDFriend, FriendGameInfo_t* pFriendGameInfo) = 0;
  virtual void ActivateGameOverlayInviteDialog(CSteamID steamIDLobby) = 0;
  virtual int GetSmallFriendAvatar(CSteamID steamIDFriend) = 0;
};

class ISteamUtils {
 public:
  virtual ~ISteamUtils() = default;
  virtual bool GetImageSize(int iImage, uint32* pnWidth, uint32* pnHeight) = 0;
  virtual bool GetImageRGBA(int iImage, uint8* pubDest, int nDestBufferSize) = 0;
};

class ISteamMatchmaking {
 public:
  virtual ~ISteamMatchmaking() = default;
  virtual SteamAPICall_t CreateLobby(ELobbyType eLobbyType, int cMaxMembers) = 0;
  virtual SteamAPICall_t JoinLobby(CSteamID steamIDLobby) = 0;
  virtual void LeaveLobby(CSteamID steamIDLobby) = 0;
  virtual bool InviteUserToLobby(CSteamID steamIDLobby, CSteamID steamIDInvitee) = 0;
  virtual int GetNumLobbyMembers(CSteamID steamIDLobby) = 0;
  virtual CSteamID GetLobbyMemberByIndex(CSteamID steamIDLobby, int iMember) = 0;
  virtual const char* GetLobbyData(CSteamID steamIDLobby, const char* pchKey) = 0;
  virtual bool SetLobbyData(CSteamID steamIDLobby, const char* pchKey, const char* pchValue) = 0;
  virtual CSteamID GetLobbyOwner(CSteamID steamIDLobby) = 0;
  virtual bool SetLobbyOwner(CSteamID steamIDLobby, CSteamID steamIDNewOwner) = 0;
};

struct IPCFailure_t {
  enum EFailureType { k_EFailureFlushedCallbackQueue, k_EFailurePipeFail };
  uint8 m_eFailureType;
};
struct SteamShutdown_t {};
struct SteamServersConnected_t {};
struct SteamServersDisconnected_t {
  EResult m_eResult;
};
struct LobbyCreated_t {
  EResult m_eResult;
  uint64 m_ulSteamIDLobby;
};
struct LobbyEnter_t {
  uint64 m_ulSteamIDLobby;
  uint32 m_EChatRoomEnterResponse;
};
struct GameLobbyJoinRequested_t {
  CSteamID m_steamIDLobby;
  CSteamID m_steamIDFriend;
};

template <class T, class P>
class CCallback {
 public:
  using func_t = void (T::*)(P*);
  CCallback(T* pObj, func_t func) : obj_(pObj), func_(func) {}

 private:
  T* obj_ = nullptr;
  func_t func_ = nullptr;
};

template <class T, class P>
class CCallResult {
 public:
  using func_t = void (T::*)(P*, bool);
  void Set(SteamAPICall_t, T*, func_t) {}
};

ISteamUser* SteamUser();
ISteamFriends* SteamFriends();
ISteamUtils* SteamUtils();
ISteamMatchmaking* SteamMatchmaking();

ESteamAPIInitResult SteamAPI_InitEx(SteamErrMsg* pOutErrMsg);
bool SteamAPI_RestartAppIfNecessary(uint32 unOwnAppID);
void SteamAPI_Shutdown();
void SteamAPI_RunCallbacks();

#include "isteamnetworkingmessages.h"
