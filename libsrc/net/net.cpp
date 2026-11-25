#line 72
#include "net.h"
#include <appagg.h>
#include <aggmemb.h>
#include <prikind.h>
#include <lg.h>
#include <lglog.h>
#include <mprintf.h>
#include <config.h>
#include <memall.h>
#include <string.h>
#include <memory.h>
#include <dlist.h>
#include <hashpp.h>
#include <hshpptem.h>
#include <initguid.h>
#include <netiid.h>
#include <dplay8.h>

struct PlayCon
{
   unsigned int id;
   char *name;
};

struct sDPlayError
{
   sDPlayError(const char *pszMsg, HRESULT hResult)
      : msg(pszMsg), hr(hResult)
   {
   }

   const char *msg;
   HRESULT hr;
};

struct sHostEnumData
{
   IDirectPlay8Address *pHost;
   IDirectPlay8Address *pDevice;
   DPN_APPLICATION_DESC desc;
};

enum eNetMsgType
{
   kNetMsgCreatePlayer,
   kNetMsgDestroyPlayer,
   kNetMsgUnused,
   kNetMsgEnumHost,
   kNetMsgSessionLost,
   kNetMsgData,
};

DEFINE_GUID(GUID_DarkSession, 0x00f682d7, 0xab11, 0x4540, 0x9f, 0xb2, 0xc4, 0x3e, 0x97, 0x35, 0x8c, 0x73);

static const DWORD g_dwDarkPort = 5198;

class cDPlayMsg;
typedef cDListNode<cDPlayMsg, 0> cDPlayMsgNode;

class cDPlayMsg : public cDPlayMsgNode
{
public:
   cDPlayMsg(const void *pData, DWORD size, DPID from, int type)
   {
      m_pData = (char *)operator new(size);
      memcpy(m_pData, pData, size);
      m_size = size;
      m_from = from;
      m_type = type;
   }

   virtual ~cDPlayMsg()
   {
      operator delete(m_pData);
   }

   char *m_pData;
   DWORD m_size;
   DPID m_from;
   int m_type;
};

class cDPlayMsgQueue : public cDList<cDPlayMsg, 0>
{
public:
   cDPlayMsgQueue()
   {
      InitializeCriticalSection(&m_cs);
   }

   ~cDPlayMsgQueue()
   {
      Clear();
      DeleteCriticalSection(&m_cs);
   }

   void Push(cDPlayMsg *pMsg)
   {
      EnterCriticalSection(&m_cs);
      Append(pMsg);
      LeaveCriticalSection(&m_cs);
   }

   cDPlayMsg *Pop()
   {
      EnterCriticalSection(&m_cs);
      cDPlayMsg *pMsg = GetFirst();
      if (pMsg)
      {
         Remove(pMsg);
         LeaveCriticalSection(&m_cs);
         return pMsg;
      }
      LeaveCriticalSection(&m_cs);
      return NULL;
   }

   cDPlayMsg *PopType(int type)
   {
      EnterCriticalSection(&m_cs);
      for (cDPlayMsg *pMsg = GetFirst(); pMsg; pMsg = pMsg->GetNext())
      {
         if (pMsg->m_type == type)
         {
            Remove(pMsg);
            LeaveCriticalSection(&m_cs);
            return pMsg;
         }
      }
      LeaveCriticalSection(&m_cs);
      return NULL;
   }

   void Clear()
   {
      while (GetFirst())
      {
         cDPlayMsg *pMsg = GetFirst();
         Remove(pMsg);
         delete pMsg;
      }
   }

   CRITICAL_SECTION m_cs;
};

class cNet;
static cNet *gNet;

static HRESULT WINAPI NetMessageHandler(PVOID pvUserContext, DWORD dwMessageType, PVOID pMessage);

static BOOL AddressToString(IDirectPlay8Address *pAddr, char *pBuf, int size)
{
   IDirectPlay8AddressIP *pAddrIP;
   if (FAILED(pAddr->QueryInterface(IID_IDirectPlay8AddressIP, (void **)&pAddrIP)))
      return FALSE;

   SOCKADDR sockAddr;
   DWORD sockAddrSize = sizeof(sockAddr);
   WCHAR wszAddr[256];
   DWORD addrSize;
   USHORT port;
   if (SUCCEEDED(pAddrIP->GetSockAddress(&sockAddr, &sockAddrSize)) && sockAddr.sa_family == AF_INET)
   {
      addrSize = sizeof(wszAddr);
      if (SUCCEEDED(pAddrIP->GetAddress(wszAddr, &addrSize, &port)))
      {
         WideCharToMultiByte(CP_ACP, 0, wszAddr, addrSize, pBuf, size, NULL, NULL);
         SafeRelease(pAddrIP);
         return TRUE;
      }
   }
   SafeRelease(pAddrIP);
   return FALSE;
}

class cNet : public cCTDelegating<INet>, public cCTAggregateMemberControl<0>
{
public:
   cNet(IUnknown *pOuter)
      : cCTDelegating<INet>(),
        cCTAggregateMemberControl<0>()
   {
      InitializeCriticalSection(&m_EnumLock);
      MI_INIT_AGGREGATION_1(pOuter, INet, kPriorityNormal, NULL);
      m_pDevice = NULL;
      m_pHost = NULL;
      m_pDP = NULL;
      m_Queue.Clear();
      m_Mode = 0;
      m_LocalPlayer = 0;
      CoInitialize(NULL);
      gNet = this;
   }

   STDMETHODIMP AddPlayerToGroup(DPID a, DPID b) { return E_FAIL; }

   STDMETHODIMP Close()
   {
      HRESULT hr = 0;
      if (m_pDP)
      {
         hr = m_pDP->Close(0);
         SafeRelease(m_pDevice);
         SafeRelease(m_pHost);
         SafeRelease(m_pDP);
         m_Mode = 0;
         m_Queue.Clear();
         m_LocalPlayer = 0;
      }
      return hr;
   }

   STDMETHODIMP CreateGroup(LPDPID a, LPDPNAME b, LPVOID c, DWORD d, DWORD e) { return E_FAIL; }

   STDMETHODIMP CreatePlayer(LPDPID a, LPDPNAME b, HANDLE c, LPVOID d, DWORD e, DWORD f)
   {
      *a = m_LocalPlayer;
      return S_OK;
   }

   STDMETHODIMP DeletePlayerFromGroup(DPID a, DPID b) { return E_FAIL; }
   STDMETHODIMP DestroyGroup(DPID a) { return E_FAIL; }

   STDMETHODIMP DestroyPlayer(DPID a)
   {
      if (m_pDP)
         return m_pDP->DestroyPeer(a, NULL, 0, 0);
      return E_FAIL;
   }

   STDMETHODIMP EnumGroupPlayers(DPID a, LPGUID b, LPDPENUMPLAYERSCALLBACK2 c, LPVOID d, DWORD e) { return E_FAIL; }
   STDMETHODIMP EnumGroups(LPGUID a, LPDPENUMPLAYERSCALLBACK2 b, LPVOID c, DWORD d) { return E_FAIL; }

   STDMETHODIMP EnumPlayers(LPGUID a, LPDPENUMPLAYERSCALLBACK2 b, LPVOID c, DWORD d)
   {
      DWORD count = 8;
      DPNID *pPlayers = (DPNID *)operator new(8 * sizeof(DPNID));
      memset(pPlayers, 0, count * sizeof(DPNID));
      m_pDP->EnumPlayersAndGroups(pPlayers, &count, DPNENUM_PLAYERS);
      for (DWORD i = 0; i < count; i++)
         b(pPlayers[i], DPPLAYERTYPE_PLAYER, NULL, 0, c);
      return S_OK;
   }

   STDMETHODIMP EnumSessions(LPDPSESSIONDESC2 a, DWORD b, LPDPENUMSESSIONSCALLBACK2 c, LPVOID d, DWORD e) { return S_OK; }
   STDMETHODIMP GetCaps(LPDPCAPS a, DWORD b) { return S_OK; }
   STDMETHODIMP GetGroupData(DPID a, LPVOID b, LPDWORD c, DWORD d) { return E_FAIL; }
   STDMETHODIMP GetGroupName(DPID a, LPVOID b, LPDWORD c) { return E_FAIL; }
   STDMETHODIMP GetMessageCount(DPID a, LPDWORD b) { return E_FAIL; }
   STDMETHODIMP GetPlayerAddress(DPID a, LPVOID b, LPDWORD c) { return E_FAIL; }
   STDMETHODIMP GetPlayerCaps(DPID a, LPDPCAPS b, DWORD c) { return E_FAIL; }

   STDMETHODIMP GetPlayerData(DPID a, LPVOID b, LPDWORD c, DWORD d)
   {
      *(long *)b = 0;
      m_PlayerData.Lookup(a, (long *)b);
      return S_OK;
   }

   STDMETHODIMP GetPlayerName(DPID a, LPVOID b, LPDWORD c) { return E_FAIL; }
   STDMETHODIMP GetSessionDesc(LPVOID a, LPDWORD b) { return E_FAIL; }
   STDMETHODIMP Initialize(LPGUID a) { return E_FAIL; }

   STDMETHODIMP Open(LPDPSESSIONDESC2 a, DWORD b)
   {
      return HostSession();
   }

   STDMETHODIMP Receive(LPDPID a, LPDPID b, DWORD c, LPVOID d, LPDWORD e)
   {
      cDPlayMsg *pMsg = m_Queue.Pop();
      if (pMsg)
      {
         if (pMsg->m_size < *e)
         {
            memcpy(d, pMsg->m_pData, pMsg->m_size);
            if (pMsg->m_type == kNetMsgData)
               *a = pMsg->m_from;
            else
               *a = DPID_SYSMSG;
            *e = pMsg->m_size;
            *b = m_LocalPlayer;
            delete pMsg;
            return S_OK;
         }
         delete pMsg;
      }
      return DPERR_NOMESSAGES;
   }

   STDMETHODIMP Send(DPID a, DPID b, DWORD c, LPVOID d, DWORD e) { return E_FAIL; }
   STDMETHODIMP SetGroupData(DPID a, LPVOID b, DWORD c, DWORD d) { return E_FAIL; }
   STDMETHODIMP SetGroupName(DPID a, LPDPNAME b, DWORD c) { return E_FAIL; }

   STDMETHODIMP SetPlayerData(DPID a, LPVOID b, DWORD c, DWORD d)
   {
      m_PlayerData.Set(a, *(int *)b);
      return S_OK;
   }

   STDMETHODIMP SetPlayerName(DPID a, LPDPNAME b, DWORD c) { return E_FAIL; }
   STDMETHODIMP SetSessionDesc(LPDPSESSIONDESC2 a, DWORD b) { return E_FAIL; }
   STDMETHODIMP AddGroupToGroup(DPID a, DPID b) { return E_FAIL; }
   STDMETHODIMP CreateGroupInGroup(DPID a, LPDPID b, LPDPNAME c, LPVOID d, DWORD e, DWORD f) { return E_FAIL; }
   STDMETHODIMP DeleteGroupFromGroup(DPID a, DPID b) { return E_FAIL; }
   STDMETHODIMP EnumConnections(LPCGUID a, LPDPENUMCONNECTIONSCALLBACK b, LPVOID c, DWORD d) { return E_FAIL; }
   STDMETHODIMP EnumGroupsInGroup(DPID a, LPGUID b, LPDPENUMPLAYERSCALLBACK2 c, LPVOID d, DWORD e) { return E_FAIL; }
   STDMETHODIMP GetGroupConnectionSettings(DWORD a, DPID b, LPVOID c, LPDWORD d) { return E_FAIL; }
   STDMETHODIMP InitializeConnection(LPVOID a, DWORD b) { return S_OK; }
   STDMETHODIMP SecureOpen(LPCDPSESSIONDESC2 a, DWORD b, LPCDPSECURITYDESC c, LPCDPCREDENTIALS d) { return E_FAIL; }
   STDMETHODIMP SendChatMessage(DPID a, DPID b, DWORD c, LPDPCHAT d) { return E_FAIL; }
   STDMETHODIMP SetGroupConnectionSettings(DWORD a, DPID b, LPDPLCONNECTION c) { return E_FAIL; }
   STDMETHODIMP StartSession(DWORD a, DPID b) { return E_FAIL; }
   STDMETHODIMP GetGroupFlags(DPID a, LPDWORD b) { return E_FAIL; }
   STDMETHODIMP GetGroupParent(DPID a, LPDPID b) { return E_FAIL; }
   STDMETHODIMP GetPlayerAccount(DPID a, DWORD b, LPVOID c, LPDWORD d) { return E_FAIL; }
   STDMETHODIMP GetPlayerFlags(DPID a, LPDWORD b) { return S_OK; }
   STDMETHODIMP GetGroupOwner(DPID a, LPDPID b) { return E_FAIL; }
   STDMETHODIMP SetGroupOwner(DPID a, DPID b) { return E_FAIL; }

   STDMETHODIMP SendEx(DPID a, DPID b, DWORD c, LPVOID d, DWORD e, DWORD f, DWORD g, LPVOID h, LPDWORD i)
   {
      DPN_BUFFER_DESC buf;
      buf.dwBufferSize = e;
      buf.pBufferData = (BYTE *)d;
      DWORD flags;
      if (c & DPSEND_GUARANTEED)
         flags = DPNSEND_GUARANTEED | DPNSEND_NOLOOPBACK | DPNSEND_COALESCE;
      else
         flags = DPNSEND_NOCOMPLETE | DPNSEND_NOLOOPBACK | DPNSEND_COALESCE;
      HRESULT hr = m_pDP->SendTo(b, &buf, 1, g, NULL, (DPNHANDLE *)&e, flags);
      return SUCCEEDED(hr) ? S_OK : E_FAIL;
   }

   STDMETHODIMP GetMessageQueue(DPID a, DPID b, DWORD c, LPDWORD d, LPDWORD e) { return E_FAIL; }
   STDMETHODIMP CancelMessage(DWORD a, DWORD b) { return E_FAIL; }
   STDMETHODIMP CancelPriority(DWORD a, DWORD b, DWORD c) { return E_FAIL; }

   STDMETHODIMP GetPlayerAddress(DPID player, char *pBuf, int size)
   {
      HRESULT hr = E_FAIL;
      pBuf[0] = '\0';
      if (!m_pDP)
         return hr;

      IDirectPlay8Address *pAddr;
      if (SUCCEEDED(m_pDP->GetPeerAddress(player, &pAddr, 0)))
      {
         if (AddressToString(pAddr, pBuf, size))
            hr = S_OK;
         if (pAddr)
            pAddr->Release();
         return hr;
      }

      IDirectPlay8Address *aAddrs[32];
      DWORD nAddrs = 32;
      if (SUCCEEDED(m_pDP->GetLocalHostAddresses(aAddrs, &nAddrs, 0)))
      {
         DWORD i;
         for (i = 0; i < nAddrs; i++)
         {
            if (AddressToString(aAddrs[i], pBuf, size))
            {
               hr = S_OK;
               break;
            }
         }
         for (i = 0; i < nAddrs; i++)
         {
            if (aAddrs[i])
               aAddrs[i]->Release();
            aAddrs[i] = NULL;
         }
      }
      return hr;
   }

   STDMETHODIMP JoinOrCreate(char *media, char *sessionName, int *created, void *rest) { return E_FAIL; }

   STDMETHODIMP_(BOOL) Host(char *media, char *sessionName)
   {
      return SUCCEEDED(Open(NULL, DPOPEN_CREATE));
   }

   STDMETHODIMP_(BOOL) Join(char *media, char *sessionName, char *IPAddress)
   {
      if (FAILED(InitPeer()))
         return E_FAIL;
      return Connect(IPAddress);
   }

   STDMETHODIMP_(DPID) SimpleCreatePlayer(char *name)
   {
      DPID dpId = 0;
      if (CreatePlayer(&dpId, NULL, NULL, NULL, 0, 0))
         ResetPlayerData(dpId, NULL);
      return dpId;
   }

   STDMETHODIMP_(DPID) IdForName(char *name)
   {
      PlayCon pc;

      pc.name = name;
      pc.id = 0;
      EnumPlayers(NULL, PlayerCallback, &pc, 0);
      return 0;
   }

private:
   static BOOL FAR PASCAL PlayerCallback(DPID dpId, DWORD dwPlayerType, LPCDPNAME lpName, DWORD dwFlags, LPVOID lpContext)
   {
      PlayCon *pc = (PlayCon *)lpContext;
      if (stricmp(lpName->lpszShortNameA, pc->name) == 0)
      {
         pc->id = dpId;
         return 0;
      }
      return 1;
   }
public:

   STDMETHODIMP_(void) ResetPlayerData(DPID player, void *user_data)
   {
      m_PlayerData.Set(player, 0);
   }

   STDMETHODIMP_(const char *) DPlayErrorAsString(HRESULT a)
   {
      return "";
   }

   virtual ~cNet()
   {
      DeleteCriticalSection(&m_EnumLock);
   }

   STDMETHOD(MessageHandler)(PVOID pvUserContext, DWORD dwMessageType, PVOID pMessage)
   {
      switch (dwMessageType)
      {
         case DPN_MSGID_CREATE_PLAYER:
         {
            DPNMSG_CREATE_PLAYER *pCreate = (DPNMSG_CREATE_PLAYER *)pMessage;
            DWORD flags = 1;
            DPN_PLAYER_INFO *pInfo = GetPeerInfo(pCreate->dpnidPlayer);
            if (pInfo)
            {
               flags = pInfo->dwPlayerFlags & (DPNPLAYER_LOCAL | DPNPLAYER_HOST);
               if ((pInfo->dwPlayerFlags & DPNPLAYER_LOCAL) || pCreate->pvPlayerContext == this)
               {
                  m_LocalPlayer = pCreate->dpnidPlayer;
                  delete pInfo;
                  return S_OK;
               }
               delete pInfo;
            }
            if (m_Mode != 2 && flags)
               break;
            DPMSG_CREATEPLAYERORGROUP msg;
            memset(&msg, 0, sizeof(msg));
            msg.dwType = DPSYS_CREATEPLAYERORGROUP;
            msg.dwPlayerType = DPPLAYERTYPE_PLAYER;
            msg.dpId = pCreate->dpnidPlayer;
            m_Queue.Push(new cDPlayMsg(&msg, sizeof(msg), DPID_SYSMSG, kNetMsgCreatePlayer));
            break;
         }

         case DPN_MSGID_DESTROY_PLAYER:
         {
            DPMSG_DESTROYPLAYERORGROUP msg;
            memset(&msg, 0, sizeof(msg));
            msg.dpId = ((DPNMSG_DESTROY_PLAYER *)pMessage)->dpnidPlayer;
            msg.dwType = DPSYS_DESTROYPLAYERORGROUP;
            msg.dwPlayerType = DPPLAYERTYPE_PLAYER;
            GetLocalData(msg.dpId, (long *)&msg.lpLocalData);
            m_Queue.Push(new cDPlayMsg(&msg, sizeof(msg), DPID_SYSMSG, kNetMsgDestroyPlayer));
            break;
         }

         case DPN_MSGID_TERMINATE_SESSION:
         {
            DPMSG_GENERIC msg;
            msg.dwType = DPSYS_SESSIONLOST;
            m_Queue.Push(new cDPlayMsg(&msg, sizeof(msg), DPID_SYSMSG, kNetMsgSessionLost));
            break;
         }

         case DPN_MSGID_ENUM_HOSTS_RESPONSE:
         {
            DPNMSG_ENUM_HOSTS_RESPONSE *pResponse = (DPNMSG_ENUM_HOSTS_RESPONSE *)pMessage;
            const DPN_APPLICATION_DESC *pDesc = pResponse->pApplicationDescription;
            EnterCriticalSection(&m_EnumLock);
            sHostEnumData *pData = (sHostEnumData *)operator new(sizeof(sHostEnumData));
            pResponse->pAddressSender->Duplicate(&pData->pHost);
            pResponse->pAddressDevice->Duplicate(&pData->pDevice);
            pData->desc = *pDesc;
            m_Queue.Push(new cDPlayMsg(pData, sizeof(sHostEnumData), DPID_SYSMSG, kNetMsgEnumHost));
            LeaveCriticalSection(&m_EnumLock);
            break;
         }

         case DPN_MSGID_CONNECT_COMPLETE:
            m_LocalPlayer = ((DPNMSG_CONNECT_COMPLETE *)pMessage)->dpnidLocal;
            break;

         case DPN_MSGID_RECEIVE:
         {
            DPNMSG_RECEIVE *pReceive = (DPNMSG_RECEIVE *)pMessage;
            m_Queue.Push(new cDPlayMsg(pReceive->pReceiveData, pReceive->dwReceiveDataSize, pReceive->dpnidSender, kNetMsgData));
            break;
         }

      }
      return S_OK;
   }

   STDMETHOD(HostSession)()
   {
      HRESULT hr;
      try
      {
         m_pDP = NULL;
         m_pDevice = NULL;
         m_pHost = NULL;
         m_LocalPlayer = 0;

         DPN_APPLICATION_DESC desc = { 0 };
         m_Mode = 2;

         CoCreateInstance(CLSID_DirectPlay8Peer, NULL, CLSCTX_INPROC_SERVER, IID_IDirectPlay8Peer, (void **)&m_pDP);
         hr = CoCreateInstance(CLSID_DirectPlay8Address, NULL, CLSCTX_INPROC_SERVER, IID_IDirectPlay8Address, (void **)&m_pDevice);
         if (FAILED(hr))
            throw sDPlayError("COM initialization failed", hr);

         desc.dwSize = sizeof(desc);
         desc.dwFlags = DPNSESSION_NODPNSVR;
         desc.guidApplication = GUID_DarkSession;
         desc.dwMaxPlayers = 8;
         desc.pwszSessionName = (WCHAR *)"d";

         hr = m_pDP->Initialize(this, NetMessageHandler, 0);
         if (FAILED(hr))
            throw sDPlayError("Could not initialize DirectPlay", hr);
         hr = m_pDevice->SetSP(&CLSID_DP8SP_TCPIP);
         if (FAILED(hr))
            throw sDPlayError("SetSP() failed", hr);
         hr = m_pDevice->AddComponent((WCHAR *)"p", &g_dwDarkPort, sizeof(DWORD), DPNA_DATATYPE_DWORD);
         if (FAILED(hr))
            throw sDPlayError("AddComponent() failed", hr);
         hr = m_pDP->Host(&desc, &m_pDevice, 1, NULL, NULL, this, 0);
         if (FAILED(hr))
            throw sDPlayError("Host() failed", hr);
      }
      catch (sDPlayError &err)
      {
         SafeRelease(m_pDevice);
         SafeRelease(m_pDP);
         LogMsg2("DPlay initialization error: %s (0x%X)", err.msg, err.hr);
         return E_FAIL;
      }
      return hr;
   }

private:
   HRESULT InitPeer()
   {
      HRESULT hr;
      try
      {
         m_pDP = NULL;
         m_pDevice = NULL;
         m_pHost = NULL;
         m_LocalPlayer = 0;
         m_Queue.Clear();
         m_Mode = 1;

         CoCreateInstance(CLSID_DirectPlay8Peer, NULL, CLSCTX_INPROC_SERVER, IID_IDirectPlay8Peer, (void **)&m_pDP);
         CoCreateInstance(CLSID_DirectPlay8Address, NULL, CLSCTX_ALL, IID_IDirectPlay8Address, (void **)&m_pDevice);
         hr = CoCreateInstance(CLSID_DirectPlay8Address, NULL, CLSCTX_ALL, IID_IDirectPlay8Address, (void **)&m_pHost);
         if (FAILED(hr))
            throw sDPlayError("COM initialization failed", hr);

         hr = m_pDP->Initialize(this, NetMessageHandler, 0);
         if (FAILED(hr))
            throw sDPlayError("Could not initialize DirectPlay", hr);
         m_pHost->SetSP(&CLSID_DP8SP_TCPIP);
         hr = m_pDevice->SetSP(&CLSID_DP8SP_TCPIP);
         if (FAILED(hr))
            throw sDPlayError("SetSP() failed", hr);
      }
      catch (sDPlayError &err)
      {
         SafeRelease(m_pDevice);
         SafeRelease(m_pHost);
         SafeRelease(m_pDP);
         LogMsg2("DPlay initialization error: %s (0x%X)", err.msg, err.hr);
         return E_FAIL;
      }
      return hr;
   }

   BOOL Connect(const char *pszAddress)
   {
      WCHAR wszAddress[150];
      if (pszAddress)
         MultiByteToWideChar(CP_ACP, 0, pszAddress, -1, wszAddress, sizeof(wszAddress) - 1);

      DPN_APPLICATION_DESC desc = { 0 };
      desc.dwSize = sizeof(desc);
      desc.guidApplication = GUID_DarkSession;

      m_pHost->AddComponent(DPNA_KEY_HOSTNAME, wszAddress, (wcslen(wszAddress) + 1) * sizeof(WCHAR), DPNA_DATATYPE_STRING);
      m_pHost->AddComponent(DPNA_KEY_PORT, &g_dwDarkPort, sizeof(DWORD), DPNA_DATATYPE_DWORD);
      if (SUCCEEDED(m_pDP->EnumHosts(&desc, m_pHost, m_pDevice, NULL, 0, 1, 0, 0, NULL, NULL, DPNENUMHOSTS_SYNC)))
      {
         cDPlayMsg *pMsg = m_Queue.PopType(kNetMsgEnumHost);
         if (pMsg)
         {
            sHostEnumData *pData = (sHostEnumData *)pMsg->m_pData;
            m_pDP->Connect(&pData->desc, pData->pHost, pData->pDevice, NULL, NULL, NULL, 0, this, NULL, NULL, DPNCONNECT_SYNC);
            pData->pHost->Release();
            pData->pDevice->Release();
            delete pMsg;
            return TRUE;
         }
      }
      return FALSE;
   }

   DPN_PLAYER_INFO *GetPeerInfo(DPNID player)
   {
      DWORD size = 0;
      HRESULT hr;
      do
         hr = m_pDP->GetPeerInfo(player, NULL, &size, 0);
      while (hr == DPNERR_CONNECTING);
      if (hr == DPNERR_BUFFERTOOSMALL)
      {
         DPN_PLAYER_INFO *pInfo = (DPN_PLAYER_INFO *)operator new(size);
         memset(pInfo, 0, size);
         pInfo->dwSize = sizeof(DPN_PLAYER_INFO);
         hr = m_pDP->GetPeerInfo(player, pInfo, &size, 0);
         return SUCCEEDED(hr) ? pInfo : NULL;
      }
      return NULL;
   }

   __declspec(noinline) void GetLocalData(long player, long *pData)
   {
      *pData = 0;
      m_PlayerData.Lookup(player, pData);
   }

   IDirectPlay8Peer *m_pDP;
   IDirectPlay8Address *m_pDevice;
   IDirectPlay8Address *m_pHost;
   DPNID m_LocalPlayer;
   int m_Mode;
   cHashTable<long, long, cScalarHashFunctions<long> > m_PlayerData;
   cDPlayMsgQueue m_Queue;
   CRITICAL_SECTION m_EnumLock;
};

static HRESULT WINAPI NetMessageHandler(PVOID pvUserContext, DWORD dwMessageType, PVOID pMessage)
{
   return gNet->MessageHandler(pvUserContext, dwMessageType, pMessage);
}

void NetCreate(void)
{
   IUnknown *pOuter;

   pOuter = _AppGetAggregated(IID_IUnknown);
#ifdef DBG_ON
   new(__FILE__, __LINE__) cNet(pOuter);
#else
   new cNet(pOuter);
#endif
   SafeRelease(pOuter);
}
