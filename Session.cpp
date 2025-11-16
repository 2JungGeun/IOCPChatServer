#include "stdafx.h"
#include "Packets.h"
#include "Session.h"
#include "SessionManager.h"

Session::Session() : m_sock(INVALID_SOCKET), m_recivedBytes(0)
, m_sending(false), m_closing(false), m_id(0), m_isUse(false)
{
    ZeroMemory(&m_address, sizeof(SOCKADDR_IN));
    m_recvCtx.session = this;
    m_recvCtx.ov.type = IOType::Recv;
    m_sendCtx.session = this;
    m_sendCtx.ov.type = IOType::Send;
}

Session::~Session()
{

}

void Session::Connect(SOCKADDR_IN* addr)
{
    memcpy(&m_address, addr, sizeof(SOCKADDR_IN));
    cout << " Client Connected: IP = " << inet_ntoa(m_address.sin_addr) << " PORT = " << ntohs(m_address.sin_port) << endl;
    SessionManager::GetInstance()->Connect(m_id, this);
}

bool Session::PostRecive()
{
    DWORD flags = 0;
    ZeroMemory(&m_recvCtx.ov.overlapped, sizeof(OVERLAPPED));

    if (WSARecv(m_sock, &m_recvCtx.wsaBuf, 1, &m_recivedBytes, &flags, &m_recvCtx.ov.overlapped, NULL) == SOCKET_ERROR)
    {
        if (WSAGetLastError() != WSA_IO_PENDING)
        {
            cout << "recv error.." << endl;
            Disconnect();
            return false;
        }
    }
    return true;
}

bool Session::PostSend()
{
    DWORD flags = 0;
    ZeroMemory(&m_sendCtx.ov.overlapped, sizeof(OVERLAPPED));

    if (WSASend(m_sock, &m_sendCtx.wsaBuf, 1, &m_recivedBytes, flags, &m_sendCtx.ov.overlapped, NULL) == SOCKET_ERROR)
    {
        if (WSAGetLastError() != WSA_IO_PENDING)
        {
            cout << "send error..." << endl;
            return false;
        }
    }
    return true;
}

void Session::Disconnect()
{
    LINGER lingerOption;
    lingerOption.l_onoff = 1;
    lingerOption.l_linger = 0;

    /// no TCP TIME_WAIT
    if (SOCKET_ERROR == setsockopt(m_sock, SOL_SOCKET, SO_LINGER, (char*)&lingerOption, sizeof(LINGER)))
    {
        cout << "linger option error..." << endl;
    }

    cout << " Client Disconnected: IP = " << inet_ntoa(m_address.sin_addr) << " PORT = " << ntohs(m_address.sin_port) << endl;
    
    CancelIoEx((HANDLE)m_sock, nullptr);
    shutdown(m_sock, SD_BOTH);
    closesocket(m_sock);
    m_sock = INVALID_SOCKET;

    SessionManager::GetInstance()->Disconnect(m_id, this);
}

void Session::HandlePacket(const uint8_t* data, size_t len)
{
    if (len < 1) return; // 최소 type 1바이트 필요

    ePacketType type = static_cast<ePacketType>(data[0]);
    size_t payloadLen = len - 1;
    std::string payload(reinterpret_cast<const char*>(data + 1), payloadLen);

    switch (type) {
    case P_CHAT:
        std::cout << m_id << "[Chat] " << payload << "\n";
        break;
    case P_LOGIN:
        std::cout << "[Login] " << payload << "\n";
        break;
    case P_TEST:
        std::cout << "[Test] " << payload << "\n";
        break;
    default:
        std::cout << "[Unknown] " << payload << "\n";
        break;
    }
}

void Session::SetSessionSocket(SOCKET sock)
{
    m_sock = sock;
}

void Session::ResetSession()
{
    if (m_sock != INVALID_SOCKET)
    {
        closesocket(m_sock);
        m_sock = INVALID_SOCKET;
    }
    ZeroMemory(&m_address, sizeof(SOCKADDR_IN));
    while (!m_sendQueue.empty())
        m_sendQueue.pop();
    m_sending = false;
}

SessionRecvBuffer* Session::GetRecvBuffer()
{
    return &m_reciveBuffer;
}

uint64_t Session::GetID()
{
    return m_id;
}