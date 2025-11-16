#include "stdafx.h"
#include "IOCPManager.h"
#include "SessionManager.h"
#include "AcceptPool.h"

#define GQCS_TIMEOUT	200

IOCPManager* IOCPManager::s_instance = nullptr;
int IOCPManager::m_threadCount = 0;


struct TinySendContext {
	OverlappedEx ov;
	SOCKET sock;
	char data[1];
};


void SendAcceptAsync(SOCKET sock);
void SendRejectAsync(SOCKET sock);

IOCPManager* IOCPManager::GetInstance()
{
	if (!s_instance)
		s_instance = new IOCPManager();
	return s_instance;
}

void IOCPManager::DestroyInstance()
{
	delete s_instance;
	s_instance = nullptr;
}

IOCPManager::IOCPManager() : m_hCP(NULL), m_listenSocket(NULL), m_shutdown(true), m_pfnAcceptEx(nullptr), m_pfnGetAcceptExSockaddrs(nullptr)
{
}


IOCPManager::~IOCPManager()
{

}

bool IOCPManager::InitIOCPServer()
{
	SYSTEM_INFO sysinfo;
	SecureZeroMemory(&sysinfo, sizeof(sysinfo));
	GetSystemInfo(&sysinfo);

	m_threadCount = sysinfo.dwNumberOfProcessors * 2;
	cout << "Thread count : " << m_threadCount << endl;

	WSADATA wsa;
	if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
		return false;

	m_listenSocket = WSASocket(AF_INET, SOCK_STREAM, IPPROTO_TCP, NULL, 0, WSA_FLAG_OVERLAPPED);

	if (m_listenSocket == NULL)
	{
		cout << "Socket Create Fail..." << endl;
		return false;
	}

	SOCKADDR_IN serveraddr;
	SecureZeroMemory(&serveraddr, sizeof(serveraddr));

	serveraddr.sin_family = AF_INET;
	serveraddr.sin_addr.s_addr = htonl(INADDR_ANY);
	serveraddr.sin_port = htons(SERVERPORT);

	//서버 종료후 재시작 시 커널에 종료되지 않고 남아있는 소켓을 재사용하기 위한 옵션
	int opt = 1;
	setsockopt(m_listenSocket, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(int));

	if (SOCKET_ERROR == bind(m_listenSocket, (SOCKADDR*)&serveraddr, sizeof(serveraddr)))
	{
		cout << "bind() Fail..." << endl;
		return false;
	}

	if (SOCKET_ERROR == listen(m_listenSocket, SOMAXCONN))
	{
		cout << "listen() Fail..." << endl;
		return false;
	}

	//I/O 용 Completion Port를 생성.
	m_hCP = CreateIoCompletionPort(INVALID_HANDLE_VALUE, NULL, 0, 0);
	if (m_hCP == NULL)
	{
		cout << "Completion Port Create Fail..." << endl;
		return false;
	}

	//I/O 용 completion Port에 listenSock 연결(Accept 대기용)
	CreateIoCompletionPort((HANDLE)m_listenSocket, m_hCP, 0, 0);
	cout << "Completion Port : " << m_hCP << endl;

	cout << "IOCP Server Init Succese..." << endl;

	if(!InitExtFuncs())
		return false;
	Sleep(5000);
	m_acceptPool.InitPool();
	Sleep(5000);
	for (int i = 0; i < ACCEPT_POOL_SIZE; i++)
	{
		PostAccept();
	}
	m_shutdown.store(false);
	return true;
}

void IOCPManager::CloseIOCP()
{
	m_shutdown.store(true);
	m_acceptPool.Stop();

	if (m_listenSocket != NULL)
		closesocket(m_listenSocket);
	for (auto h : m_hWorkerThreads)
		CloseHandle(h);
	CloseHandle(m_hCP);

	WSACleanup();
}

bool IOCPManager::CreateIOThread()
{
	for (int i = 0; i < m_threadCount; ++i)
	{
		DWORD dwThreadId;
		HANDLE threadHandle = (HANDLE)_beginthreadex(NULL, 0, WorkerThread, (LPVOID)this, 0, (unsigned int*)&dwThreadId);

		if (threadHandle == INVALID_HANDLE_VALUE)
		{
			cout << "Create Thread Fail... " << endl;
			return false;
		}
		cout << "Created Thread No. " << i + 1 << endl;
		m_hWorkerThreads.push_back(threadHandle);
	}

	return true;
}

bool IOCPManager::InitExtFuncs()
{
	GUID guidAcceptEx = WSAID_ACCEPTEX;
	GUID guidGetAddrs = WSAID_GETACCEPTEXSOCKADDRS;
	DWORD bytes = 0;
	if (WSAIoctl(m_listenSocket, SIO_GET_EXTENSION_FUNCTION_POINTER,
		&guidAcceptEx, sizeof(guidAcceptEx), &m_pfnAcceptEx, sizeof(m_pfnAcceptEx),
		&bytes, nullptr, nullptr) != 0)
	{
		return false;
	}
	if (WSAIoctl(m_listenSocket, SIO_GET_EXTENSION_FUNCTION_POINTER,
		&guidGetAddrs, sizeof(guidGetAddrs), &m_pfnGetAcceptExSockaddrs,
		sizeof(m_pfnGetAcceptExSockaddrs), &bytes, nullptr, nullptr) != 0)
	{
		return false;
	}
	return true;

}

PVOID IOCPManager::GetSockExtAPI(GUID guidFn)
{
	PVOID pfnEx = NULL;
	GUID guid = guidFn;
	DWORD dwBytes = 0;
	LONG lRet = WSAIoctl
	(
		m_listenSocket,
		SIO_GET_EXTENSION_FUNCTION_POINTER,
		&guid,
		sizeof(guid),
		&pfnEx,
		sizeof(pfnEx),
		&dwBytes,
		NULL,
		NULL
	);
	if (lRet == SOCKET_ERROR)
		return NULL;
	return pfnEx;
}

HANDLE IOCPManager::GetCPHandle()
{
	return m_hCP;
}

int IOCPManager::GetThreadCount()
{
	return m_threadCount;
}

vector<HANDLE>* IOCPManager::GetWorkerThreadHandles()
{
	return &m_hWorkerThreads;
}

unsigned int WINAPI IOCPManager::WorkerThread(LPVOID lpParam)
{
	IOCPManager* self = static_cast<IOCPManager*>(lpParam);
	self->WorkerProc();
	return 0;
}

void IOCPManager::WorkerProc()
{
	HANDLE hCompletionPort = IOCPManager::GetInstance()->GetCPHandle();
	DWORD dwTransferred;
	LPOVERLAPPED pOvEX = nullptr;
	ULONG_PTR completionKey = NULL;

	while (true)
	{
		bool ret = GetQueuedCompletionStatus(hCompletionPort, &dwTransferred, &completionKey,
			&pOvEX, -1);

		// 종료 신호 처리 (NULL이면 종료 명령)
		if (completionKey == 0 && pOvEX == nullptr)
		{
			Log("IOCP shutdown signal received");
			break;
		}

		// OverlappedEx 구조체로 캐스팅
		OverlappedEx* ovEx = (pOvEX != nullptr) ? CONTAINING_RECORD(pOvEX, OverlappedEx, overlapped) : nullptr;
		Session* session = reinterpret_cast<Session*>(completionKey);

		// GetQueuedCompletionStatus 실패 케이스 처리
		if (ret == FALSE)
		{
			if (ovEx->type == IOType::Accept)
			{
				AcceptContext* acceptCtx = (AcceptContext*)ovEx;
				if (acceptCtx->acceptSocket != INVALID_SOCKET) {
					closesocket(acceptCtx->acceptSocket);
					acceptCtx->acceptSocket = INVALID_SOCKET;
				}
				// 서버가 종료 중이 아니면 다시 AcceptEx 발행
				if (!m_shutdown.load())
				{
					PostAccept(acceptCtx);
				}

				continue;
			}

			DWORD err = GetLastError();

			switch (err)
			{
			case ERROR_NETNAME_DELETED:
			case WSAECONNABORTED:
			case WSAECONNRESET:
			case WSAENETDOWN:
				session->Disconnect();
				Log("Client disconnected", err);
				continue;

			case ERROR_OPERATION_ABORTED:
				// CancelIoEx()로 취소된 경우
				Log("I/O operation aborted", err);
				continue;

			default:
				Log("Unknown I/O error", err);
				continue;
			}
		}

		// bytesTransferred == 0 : 정상 종료 or remote disconnect
		if (dwTransferred == 0)
		{
			if (ovEx->type == IOType::Recv)
			{
				if (session)
				{
					session->Disconnect();
					Log("Client disconnected (graceful close)");
					continue;
				}
			}
			else if (ovEx->type == IOType::Accept)
			{
				
			}
			else
			{
				// 다른 IO 타입에서 0 bytes가 왔을 때는 로그 남기기
				Log("I/O completed with 0 bytes (non-Recv)");
			}
		}

		// ret == TRUE: 정상 완료
		if (pOvEX == nullptr) {
			// 드물지만 성공인데 overlapped가 null이면 무시하거나 로그
			cerr << "GQCS returned TRUE but overlapped == NULL\n";
			continue;
		}

		OverlappedEx* ctx = CONTAINING_RECORD(pOvEX, OverlappedEx, overlapped);

		switch (ctx->type) {
		case IOType::Accept:
			// AcceptEx가 성공적으로 완료됨
			OnAcceptComplete(reinterpret_cast<AcceptContext*>(ctx));
			break;

		case IOType::Recv:
			OnReceiveComplete(reinterpret_cast<Session*>(completionKey), reinterpret_cast<SessionContext*>(ctx), dwTransferred);
			break;

		case IOType::Send:
			if (reinterpret_cast<Session*>(completionKey) == nullptr) {
				TinySendContext* tctx = reinterpret_cast<TinySendContext*>(ctx);
				closesocket(tctx->sock);
				delete tctx;
			}
			else {
				// 전송 완료 (응답 전송 후 ctx 정리 등)
				// 만약 send 후 재시 recv가 필요하면 StartRecv 호출
				//OnSendComplete(reinterpret_cast<Session*>(completionKey), reinterpret_cast<SessionContext*>(ctx), dwTransferred);
				TinySendContext* tctx = reinterpret_cast<TinySendContext*>(ctx);
				delete tctx;
			}
			break;
		case IOType::Disconnect:
			reinterpret_cast<Session*>(completionKey)->Disconnect();
			break;
		default:
			// 알려지지 않은 작업
			Log("Unknown IO operation");
			break;
		}
	}
	return;
}

void IOCPManager::PostAccept()
{
	AcceptContext* ctx = m_acceptPool.Acquire();
	bool ret = m_pfnAcceptEx(
		m_listenSocket, ctx->acceptSocket,
		ctx->buffer, 0, sizeof(sockaddr_in) + 16, sizeof(sockaddr_in) + 16,
		NULL, &ctx->ov.overlapped
	);

	if (!ret && WSAGetLastError() != ERROR_IO_PENDING)
	{
		cerr << "[ERROR] AcceptEx 선게시 실패\n";
		m_acceptPool.Release();
		PostAccept();
	}
}

void IOCPManager::PostAccept(AcceptContext* ctx)
{
	ctx = m_acceptPool.Acquire(ctx);
	BOOL ret = m_pfnAcceptEx(
		m_listenSocket, ctx->acceptSocket,
		ctx->buffer, 0,
		sizeof(sockaddr_in) + 16, sizeof(sockaddr_in) + 16,
		NULL, &ctx->ov.overlapped
	);

	// ERROR_IO_PENDING이 아니면 에러(즉시 실패)
	if (!ret && WSAGetLastError() != ERROR_IO_PENDING)
	{
		closesocket(ctx->acceptSocket);
		ctx->acceptSocket = INVALID_SOCKET;
		cerr << "[ERROR] AcceptEx 선게시 실패\n";
		// 실패 시 재시도
		PostAccept(ctx);
	}

}

bool IOCPManager::OnAcceptComplete(AcceptContext* ctx)
{

	SOCKET clientSock = ctx->acceptSocket;

	BOOL flag = TRUE;
	setsockopt(ctx->acceptSocket, IPPROTO_TCP, TCP_NODELAY, (char*)&flag, sizeof(flag));

	// listen socket과 option 맞추기
	if (SOCKET_ERROR == setsockopt(
		ctx->acceptSocket, SOL_SOCKET,
		SO_UPDATE_ACCEPT_CONTEXT,
		(char*)&m_listenSocket,
		sizeof(m_listenSocket)))
	{
		closesocket(ctx->acceptSocket);
		ctx->acceptSocket = INVALID_SOCKET;
		PostAccept(ctx);
		return false;
	}

	// 클라이언트 주소 뽑기
	SOCKADDR* localAddr = nullptr;
	SOCKADDR* remoteAddr = nullptr;
	int localLen = 0, remoteLen = 0;

	m_pfnGetAcceptExSockaddrs(
		ctx->buffer,
		0,
		sizeof(SOCKADDR_IN) + 16,
		sizeof(SOCKADDR_IN) + 16,
		&localAddr,
		&localLen,
		&remoteAddr,
		&remoteLen
	);

	ctx->acceptSocket = INVALID_SOCKET;
	PostAccept(ctx);

	// 7) Session 객체 생성 + IOCP 등록
	Session* session = SessionManager::GetInstance()->AllocateSession(clientSock);

	ULONG_PTR completionKey = (session != nullptr) ? reinterpret_cast<ULONG_PTR>(session) : 0;
	HANDLE h = CreateIoCompletionPort((HANDLE)clientSock, m_hCP, completionKey, 0);
	if (h == NULL)
	{
		int err = GetLastError();
		// cleanup
		printf("CreateIoCompletionPort failed. err=%d\n", err);
		if (session)
			SessionManager::GetInstance()->ReleaseSession(session);
		else
			closesocket(clientSock);
		return false;
	}

	if (session != nullptr)
	{	
		// 8) 첫 WSARecv 재발행
		SendAcceptAsync(clientSock);
		session->Connect(reinterpret_cast<SOCKADDR_IN*>(remoteAddr));
		session->PostRecive();
		cout << "객체 생성 완료 : PostRecive 실행됨" << endl;

	}
	else
	{
		// 접속 수용 확인용 send
		SendRejectAsync(clientSock);
		Log("Session pool exhausted, client disconnected");
		return false;
	}
	return true;
}

bool IOCPManager::OnReceiveComplete(Session* session, SessionContext* ctx, DWORD dwTransferred)
{

	if (session == nullptr)
	{
		cout << "Recive Client is nullptr" << endl;
		return false;
	}

	// 1) RecvBuffer에 추가
	if (!session->GetRecvBuffer()->append(reinterpret_cast<const uint8_t*>(ctx->buffer), dwTransferred))
	{
		// 공간 부족 → 프로토콜 오류 또는 flood
		session->Disconnect();
		return false;
	}

	// 2) 패킷을 모두 꺼내서 처리
	while (session->GetRecvBuffer()->hasCompletePacket())
	{
		std::vector<uint8_t> packet = session->GetRecvBuffer()->popPacket();
		session->HandlePacket(packet.data(), packet.size());
	}

	// 3) 다시 WSARecv 재발행
	session->PostRecive();   // WSARecv 재요청 함수
	return true;
}

bool IOCPManager::OnSendComplete(Session* session, SessionContext* ctx, DWORD dwTransferred)
{
	//if (client == nullptr)
	//{
	//	printf_s("SendCompletion client returned nullptr! \n");
	//	return false;
	//}

	///// 전송 다 되었는지 확인하는 것 처리..
	//if (ctx->wsaBuf.len != dwTransferred)
	//{
	//	delete ctx;
	//	return false;
	//}

	//delete ctx;
	//return true;
	return true;
}

bool IOCPManager::OnDisconnectComplete(Session* session, SessionContext* ctx, DWORD dwTransferred)
{
	session->Disconnect();
	return true;
}

void IOCPManager::Log(const char* msg)
{
	std::cout << "[INFO] " << msg << "\n";
}

void IOCPManager::Log(const char* msg, DWORD err)
{
	if (err)
		std::cout << "[ERROR] " << msg << " (" << err << ")\n";
	else
		std::cout << "[INFO] " << msg << "\n";
}

bool IOCPManager::GetServerState()
{
	return m_shutdown.load();
}

void SendRejectAsync(SOCKET sock)
{
	// 이 함수 호출 전에 이미 CreateIoCompletionPort(clientSock, m_hCP, 0, 0)로
	// clientSock을 CP에 등록했다고 가정하거나 여기서 등록해도 됨.
	auto tctx = new TinySendContext();
	ZeroMemory(&tctx->ov, sizeof(tctx->ov));
	tctx->ov.type = IOType::Send; // 또는 별도 타입 표기
	tctx->data[0] = 0x00;
	tctx->sock = sock;

	WSABUF buf;
	buf.buf = tctx->data;
	buf.len = 1;

	DWORD sent = 0;
	int ret = WSASend(sock, &buf, 1, &sent, 0, &tctx->ov.overlapped, nullptr);
	if (ret == SOCKET_ERROR && WSAGetLastError() != WSA_IO_PENDING) {
		delete tctx;
		// 실패 시엔 그냥 closesocket
		closesocket(sock);
	}
}

void SendAcceptAsync(SOCKET sock)
{
	auto tctx = new TinySendContext();
	ZeroMemory(&tctx->ov, sizeof(tctx->ov));
	tctx->ov.type = IOType::Send; // 또는 별도 타입 표기
	tctx->data[0] = 0x01;
	tctx->sock = sock;

	WSABUF buf;
	buf.buf = tctx->data;
	buf.len = 1;

	DWORD sent = 0;
	int ret = WSASend(sock, &buf, 1, &sent, 0, &tctx->ov.overlapped, nullptr);
	if (ret == SOCKET_ERROR)
	{
		if (WSAGetLastError() != WSA_IO_PENDING)
		{
			delete tctx;
			return;
		}
	}
}
