#include "stdafx.h"
#include "SessionManager.h"

SessionManager* SessionManager::s_instance = nullptr;

SessionManager* SessionManager::GetInstance()
{
	if (!s_instance)
		s_instance = new SessionManager();
	return s_instance;
}

void SessionManager::DestroyInstance()
{
	delete s_instance;
	s_instance = nullptr;
}

SessionManager::SessionManager() : mClientCount(0) {
	InitializeCriticalSection(&m_CS);
}
SessionManager::~SessionManager()
{
	DeleteCriticalSection(&m_CS);
}

Session* SessionManager::AllocateSession(SOCKET sock)
{
	Session* s = m_sessionPool.Allocate();
	if (s == nullptr)
		return nullptr;
	s->SetSessionSocket(sock);
}

void SessionManager::ReleaseSession(Session* session)
{
	m_sessionPool.Release(session);
}

void SessionManager::Connect(uint64_t id, Session* session)
{
	//m_sessionList.emplace(id, session);
}

void SessionManager::Disconnect(uint64_t id, Session* session)
{
	m_sessionPool.Release(session);
}