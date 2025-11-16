#include "stdafx.h"
#include "AcceptPool.h"

AcceptExPool::AcceptExPool()
	:m_poolSize(ACCEPT_POOL_SIZE), m_lowWatermark(ACCEPT_LOW_MARK), m_refillBatch(ACCEPT_REFILL_BATCH)
	, m_index(-1), m_shutdown(false)
{
	m_contexts.resize(m_poolSize);
}

AcceptExPool::~AcceptExPool()
{
	Stop();
	for (auto& e : m_contexts)
	{
		if (e.acceptSocket != INVALID_SOCKET)
		{
			closesocket(e.acceptSocket);
			e.acceptSocket = INVALID_SOCKET;
		}
	}
}

void AcceptExPool::InitPool()
{
	for (size_t i = 0; i < m_poolSize; ++i)
	{
		m_contexts[i].acceptSocket = move(CreateSocket());
	}
	m_creatorThread = thread(&AcceptExPool::CreatorThreadProc, this);
}

SOCKET AcceptExPool::CreateSocket()
{
	SOCKET s = WSASocketW(AF_INET, SOCK_STREAM, IPPROTO_TCP, nullptr, 0, WSA_FLAG_OVERLAPPED);
	if (s == INVALID_SOCKET)
	{
		int err = WSAGetLastError();
		std::cerr << "[Producer] WSASocket failed: " << err << "\n";
	}
	return s;
}

AcceptContext* AcceptExPool::Acquire()
{
	lock_guard<mutex> lock(m_ctxMutex);
	m_index = (m_index + 1) % m_contexts.size();;
	return &m_contexts[m_index];
}

AcceptContext* AcceptExPool::Acquire(AcceptContext* ctx)
{
	ctx->ResetContext();
	unique_lock<mutex> lock(m_sockMutex);
	m_acquisitionCV.wait(lock, [this]() { return !m_sockQueue.empty() || m_shutdown.load(); });
	if (m_shutdown.load())
		return nullptr;
	ctx->acceptSocket = m_sockQueue.front();
	m_sockQueue.pop();

	// 하나 빼고 나서 잔여량이 적으면 refill 요청 신호
	if (m_sockQueue.size() <= m_lowWatermark)
		m_creationCV.notify_one();

	return ctx;
}

void AcceptExPool::Release()
{
	unique_lock<mutex> lock(m_ctxMutex);
	m_index = (m_index == 0) ? m_contexts.size() - 1 : (m_index - 1) % m_contexts.size();;
}

void AcceptExPool::Stop()
{
	m_shutdown.store(true);
	m_creationCV.notify_all();
	m_acquisitionCV.notify_all();

	if (m_creatorThread.joinable())
		m_creatorThread.join();

	// 소켓 정리
	{
		lock_guard<mutex> lock(m_sockMutex);
		while (!m_sockQueue.empty()) {
			closesocket(m_sockQueue.front());
			m_sockQueue.pop();
		}
	}
}

void AcceptExPool::CreatorThreadProc()
{
	while (!m_shutdown.load())
	{
		unique_lock<mutex> lock(m_sockMutex);
		m_creationCV.wait(lock,
			[this]() {return m_shutdown.load() || m_sockQueue.size() <= m_lowWatermark;}
		);

		if (m_shutdown.load())
			break;

		size_t need = m_refillBatch;
		lock.unlock();

		std::vector<SOCKET> created;
		created.reserve(m_refillBatch);

		for (size_t i = 0; i < need && !m_shutdown; ++i)
		{
			SOCKET s = CreateSocket();
			if (s != INVALID_SOCKET)
			{
				created.push_back(s);
			}
		}

		lock.lock();
		for (auto s : created)
			m_sockQueue.push(s);
		lock.unlock();
		m_acquisitionCV.notify_all();
	}
}

// 현재 대기 socket 개수 (디버깅용)
size_t AcceptExPool::sockCount()
{
	std::lock_guard<std::mutex> lock(m_sockMutex);
	return m_sockQueue.size();
}