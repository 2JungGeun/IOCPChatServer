#pragma once
#include "stdafx.h"

class SessionRecvBuffer
{
public:
    explicit SessionRecvBuffer(size_t capacity = 4096)
        : buffer(capacity), capacity_(capacity), readPos(0), writePos(0)
    {
        if (capacity_ < 4) throw std::invalid_argument("capacity must be >= 4");
    }

    // append: WSARecv가 읽은 데이터를 버퍼에 추가
    // 반환값: 성공(true) 또는 공간 부족(false)
    bool append(const uint8_t* data, size_t length) {
        if (length == 0) return true;
        if (length > freeSpace()) return false; // 고정 링: 공간 부족 시 실패

        // 쓰기 위치에서 연속 영역에 적재 가능하면 한 번에, 아니면 둘로 나눠서 작성
        if (writePos + length <= capacity_) {
            std::memcpy(buffer.data() + writePos, data, length);
        }
        else {
            size_t firstPart = capacity_ - writePos;
            std::memcpy(buffer.data() + writePos, data, firstPart);
            std::memcpy(buffer.data(), data + firstPart, length - firstPart);
        }
        writePos = (writePos + length) % capacity_;
        return true;
    }

    // 버퍼에 남아있는 바이트 수 (읽을 수 있는 양)
    size_t used() const {
        if (writePos >= readPos) return writePos - readPos;
        return capacity_ - readPos + writePos;
    }

    // 쓰기 가능한 남은 공간(항상 한 칸은 비워둠)
    size_t freeSpace() const {
        // free = capacity - used - 1
        return capacity_ - used() - 1;
    }

    size_t capacity() const { return capacity_; }

    // 헤더가 2바이트로 패킷 길이를 가지는 TLV(Length-prefixed) 프로토콜 예시
    // hasCompletePacket: 현재 버퍼에 완전한 패킷이 있는지 검사
    bool hasCompletePacket() const {
        if (used() < 2) return false; // 헤더 미완
        uint16_t len = peekUint16BEAt(0); // 헤더는 버퍼 시작(readPos) 기준 offset 0
        // len: payload 길이(바이트)
        return used() >= static_cast<size_t>(2 + len);
    }

    // 패킷을 꺼내서 vector로 반환 (헤더는 제거됨)
    // 예외: 완전한 패킷이 없으면 runtime_error
    std::vector<uint8_t> popPacket() {
        if (!hasCompletePacket()) throw std::runtime_error("incomplete packet");
        uint16_t len = peekUint16BEAt(0);
        std::vector<uint8_t> out;
        out.resize(len);

        // skip header
        skip(2);
        read(out.data(), len);
        return out;
    }

    // peek: 읽지 않고 데이터를 복사(오프셋은 readPos 기준)
    // throws if not enough data
    void peek(uint8_t* dst, size_t len, size_t offset = 0) const {
        if (used() < offset + len) throw std::runtime_error("peek overrun");
        size_t start = (readPos + offset) % capacity_;
        if (start + len <= capacity_) {
            std::memcpy(dst, buffer.data() + start, len);
        }
        else {
            size_t first = capacity_ - start;
            std::memcpy(dst, buffer.data() + start, first);
            std::memcpy(dst + first, buffer.data(), len - first);
        }
    }

    // read: 데이터를 읽고 소비(포인터 dst에 복사 후 skip)
    void read(uint8_t* dst, size_t len) {
        peek(dst, len, 0);
        skip(len);
    }

    // skip: len 바이트를 소비 (읽기 포지션 이동)
    void skip(size_t len) {
        if (len > used()) throw std::runtime_error("skip overrun");
        readPos = (readPos + len) & (capacity_ - 1);
    }

    // clear buffer (reset)
    void clear() {
        readPos = writePos = 0;
    }

private:
    // 내부 유틸: readPos 기준 offset에 있는 2바이트를 BE로 읽음 (네트워크 바이트 오더)
    uint16_t peekUint16BEAt(size_t offset) const {
        uint16_t v;
        peek(reinterpret_cast<uint8_t*>(&v), 2, offset);
        v = ntohs(v);
        return v;
    }

private:
    std::vector<uint8_t> buffer;
    size_t capacity_;
    size_t readPos;   // 읽을 위치 [0, capacity_)
    size_t writePos;  // 쓸 위치 [0, capacity_)
};

