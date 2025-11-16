#pragma once
#include "stdafx.h"
#include "Session.h"

// -------------------- 설정 --------------------
// 버퍼 크기, 세션 풀 크기, AcceptEx 선게시 개수 등 서버 전체에서 사용하는 상수 정의
constexpr int MAX_SESSION = 1000;      // 최대 동시 접속 세션 수

/*
 * SessionPool은 미리 할당된 세션 객체를 풀에서 관리합니다.
 * - Allocate(): 사용 가능한 세션을 반환(없으면 nullptr)
 * - Release(): 사용이 끝난 세션을 풀에 반납
 * - GetActiveSessions(): 현재 사용 중인 세션 목록 반환(브로드캐스트 등에서 활용)
 * - 내부적으로 std::queue와 std::vector로 관리, 동시성 보호를 위해 mutex 사용
 */
class SessionPool {
public:
    SessionPool();
    ~SessionPool();
    Session* Allocate();
    void Release(Session* session);
    std::vector<Session*> GetActiveSessions();
private:
    std::vector<Session*> m_sessions; // 전체 세션 객체
    std::queue<Session*> m_freeList;  // 사용 가능한 세션 큐
    std::mutex m_mutex;                 // 동시성 보호
    std::atomic<uint64_t> m_idGen;    // 세션 ID 발급기
};
