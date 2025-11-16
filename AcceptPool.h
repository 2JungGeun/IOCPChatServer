#pragma once
#include"Overlapped.h"

constexpr size_t ACCEPT_POOL_SIZE = 64;
constexpr size_t ACCEPT_BUFFER_SIZE = 2 * (sizeof(SOCKADDR_IN) + 16);
constexpr size_t ACCEPT_LOW_MARK = 16;
constexpr size_t ACCEPT_REFILL_BATCH = 48;

struct AcceptContext {
    OverlappedEx ov;
    SOCKET acceptSocket;
    char buffer[ACCEPT_BUFFER_SIZE];

    AcceptContext() : acceptSocket(INVALID_SOCKET)
    {
        ZeroMemory(&ov.overlapped, sizeof(OVERLAPPED));
        ov.type = IOType::Accept;
    }

    void ResetContext()
    {
        if (acceptSocket != INVALID_SOCKET)
        {
            closesocket(acceptSocket);
            acceptSocket = INVALID_SOCKET;
        }
        ZeroMemory(&ov.overlapped, sizeof(OVERLAPPED));
    }
};

class AcceptExPool {
public:
    AcceptExPool();
    ~AcceptExPool();
    void InitPool();
    AcceptContext* Acquire(); //초기 Accept시에만 사용 nullptr 반환 x
    AcceptContext* Acquire(AcceptContext* ctx); // ※nullptr 반환 가능 처리 필요
    void Release();
    void Stop();

private:
    SOCKET CreateSocket();
    void CreatorThreadProc();
    size_t sockCount();

    const size_t m_poolSize;
    const size_t m_lowWatermark;
    const size_t m_refillBatch;

    vector<AcceptContext> m_contexts;
    int m_index;
    mutex m_ctxMutex;

    condition_variable m_acquisitionCV;
    condition_variable m_creationCV;

    queue<SOCKET> m_sockQueue;
    mutex m_sockMutex;

    atomic<bool> m_shutdown;
    thread m_creatorThread;
};
