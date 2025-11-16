#pragma once
#include "AcceptPool.h"
#include "SessionPool.h"
class ClientSession;
struct ClientContext;

class IOCPManager
{
public:
	static IOCPManager* GetInstance();
	void DestroyInstance();
	bool InitIOCPServer();
	void CloseIOCP();
	bool CreateIOThread();

	HANDLE GetCPHandle();
	vector<HANDLE>* GetWorkerThreadHandles();
	int GetThreadCount();
	bool GetServerState();

private:
	IOCPManager();
	~IOCPManager();
	IOCPManager(const IOCPManager&) = delete;            // 복사 금지
	IOCPManager& operator=(const IOCPManager&) = delete;  // 대입 금지

	static unsigned int WINAPI WorkerThread(LPVOID lpParam);
	bool OnAcceptComplete(AcceptContext* ctx);
	bool OnReceiveComplete(Session* session, SessionContext* ctx, DWORD dwTransferred);
	bool OnSendComplete(Session* session, SessionContext* ctx, DWORD dwTransferred);
	bool OnDisconnectComplete(Session* session, SessionContext* ctx, DWORD dwTransferred);
	void WorkerProc();
	void Log(const char* msg);
	void Log(const char* msg, DWORD err);
    PVOID GetSockExtAPI(GUID guid);
	bool InitExtFuncs();
	void PostAccept();
	void PostAccept(AcceptContext* ctx);

	static IOCPManager* s_instance;
	static int m_threadCount;

	HANDLE m_hCP;
	SOCKET m_listenSocket;
	AcceptExPool m_acceptPool;
	LPFN_ACCEPTEX m_pfnAcceptEx;
	LPFN_GETACCEPTEXSOCKADDRS m_pfnGetAcceptExSockaddrs;

	vector<HANDLE> m_hWorkerThreads;

	atomic<bool> m_shutdown;
};