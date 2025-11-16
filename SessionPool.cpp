#include "stdafx.h"
#include "SessionPool.h"

SessionPool::SessionPool() : m_idGen(1) {
    for (size_t i = 0; i < MAX_SESSION; ++i) {
        Session* s = new Session();
        m_freeList.push(s);
        m_sessions.push_back(s);
    }
}

SessionPool::~SessionPool() {
    for (auto* s : m_sessions) delete s;
}

// 세션 임대: 풀에서 사용 가능한 세션 반환, 없으면 nullptr
Session* SessionPool::Allocate() {
    lock_guard<mutex> lock(m_mutex);
    if (m_freeList.empty()) return nullptr;
    Session* s = m_freeList.front();
    m_freeList.pop();
    s->m_id = m_idGen++;
    s->m_isUse = true;
    s->m_recivedBytes = 0;
    s->m_sending = false;
    s->m_closing = false;
    return s;
}

// 세션 반납: 사용이 끝난 세션을 풀에 다시 넣음
void SessionPool::Release(Session* session) {
    session->ResetSession();
    lock_guard<mutex> lock(m_mutex);
    m_freeList.push(session);
}

// 현재 사용 중인 세션 목록 반환(브로드캐스트 등에서 활용)
std::vector<Session*> SessionPool::GetActiveSessions() {
    std::lock_guard<std::mutex> lock(m_mutex);
    std::vector<Session*> out;
    for (auto* s : m_sessions) {
        if (s->m_isUse) out.push_back(s);
    }
    return out;
}