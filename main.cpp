// IOCP_Server.cpp : 콘솔 응용 프로그램에 대한 진입점을 정의합니다.
//

#include "stdafx.h"
#include "SessionManager.h"
#include "IOCPManager.h"

#define _CRTDBG_MAP_ALLOC
#include <stdlib.h>
#include <crtdbg.h>

int _tmain(int argc, _TCHAR* argv[])
{
	_CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
	auto iocpManager = IOCPManager::GetInstance();
	Sleep(5000);
	auto sessionManager = SessionManager::GetInstance();
	Sleep(5000);
	if (iocpManager->InitIOCPServer() == false)
		return -1;

	if (iocpManager->CreateIOThread() == false)
		return -1;
	if (iocpManager->GetServerState())
		return -1;

	std::cout << "Server started. Press ENTER to stop.\n";
	getchar();

	// 1) 모든 worker에 종료 패킷 보내기
	for (int i = 0; i < iocpManager->GetThreadCount(); i++) {
		PostQueuedCompletionStatus(iocpManager->GetCPHandle(), 0, 0, nullptr);
	}

	// 2) worker thread들 join (Wait)
	WaitForMultipleObjects(
		(DWORD)iocpManager->GetWorkerThreadHandles()->size(),
		iocpManager->GetWorkerThreadHandles()->data(),
		TRUE,
		INFINITE
	);

	iocpManager->CloseIOCP();

	sessionManager->DestroyInstance();
	iocpManager->DestroyInstance();

	cout << "End IOCP Server..." << endl;
	Sleep(10000);
	_CrtDumpMemoryLeaks();
    return 0;
}

