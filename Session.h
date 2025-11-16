#pragma once
#include "stdafx.h"
#include "Overlapped.h"
#include "RecvRingBuffer.h"


constexpr int BUFFER_SIZE = 1024; // RingBuffer크기보다는 작게 설정

class Session;

struct SessionContext
{
    OverlappedEx ov;
    WSABUF wsaBuf;
    char buffer[BUFFER_SIZE];
    Session* session;
    SessionContext() : session(nullptr)
    {
        ZeroMemory(&ov.overlapped, sizeof(OVERLAPPED));
        wsaBuf.buf = buffer;
        wsaBuf.len = BUFFER_SIZE;
        ov.type = IOType::None;
    }
};

class Session
{
public:
    Session();
    ~Session();

    void Connect(SOCKADDR_IN* addr);
    bool PostRecive();
    bool PostSend();
    void Disconnect();
    void HandlePacket(const uint8_t* data, size_t len);
    void SetSessionSocket(SOCKET sock);
    void ResetSession();
    SessionRecvBuffer* GetRecvBuffer();
    uint64_t GetID();

private:

    SOCKET m_sock;
    SOCKADDR_IN	m_address;
    SessionRecvBuffer m_reciveBuffer;
    DWORD m_recivedBytes;
    std::queue<std::vector<char>> m_sendQueue;
    std::mutex m_sendMutex;
    SessionContext m_recvCtx, m_sendCtx;
    std::atomic<bool> m_sending;
    std::atomic<bool> m_closing;
    uint64_t m_id;
    std::atomic<bool> m_isUse;

    friend class SessionPool;
};
