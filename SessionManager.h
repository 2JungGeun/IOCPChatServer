#pragma once
#include "SessionPool.h"

/*
클라이언트 관리자.
클라이언트 증감이나 생성, 파괴등을 맡음.
접근 제한을 위해 CRITICAL_SECTION을 사용함.
추후 변경 가능.
클라이언트 관리를 위한 stl list 사용
추후 stl map으로 변경 예정.
*/

typedef map<uint64_t, Session*> SessionList;

class SessionManager
{
public:

	static SessionManager* GetInstance();
	void DestroyInstance();

	Session* AllocateSession(SOCKET sock);
	void ReleaseSession(Session* session);

	void Connect(uint64_t id, Session* session);
	void Disconnect(uint64_t id, Session* session);

private:

	SessionManager();
	~SessionManager();
	SessionManager(const SessionManager&) = delete;            // 복사 금지
	SessionManager& operator=(const SessionManager&) = delete;  // 대입 금지

	static SessionManager* s_instance;


	SessionList m_sessionList;
	SessionPool m_sessionPool;

	int mClientCount;

	CRITICAL_SECTION m_CS;
};