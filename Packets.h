#pragma once
#include"stdafx.h"

enum ePacketType : uint8_t {
    P_CHAT = 1,
    P_LOGIN = 2,
    P_TEST = 99
};
//
//
//// -------------------- 패킷 타입 정의 --------------------
//enum PacketType {
//    PKT_ECHO = 1,
//    PKT_BROADCAST = 2,
//    // 필요시 확장
//};
//
//// -------------------- 패킷 파이프라인 --------------------
///*
// * Packet 구조체는 하나의 논리적 메시지를 표현합니다.
// * [len][type][payload] 구조로, len/type은 2바이트씩, payload는 가변 길이입니다.
// * - len: 전체 패킷 길이(헤더 포함)
// * - type: 명령 코드(예: 1=ECHO, 2=BROADCAST 등)
// * - payload: 실제 데이터(문자열, 바이너리 등)
// */
//struct Packet {
//    uint16_t type;
//    std::vector<char> payload;
//};
//
///*
// * PacketPipeline 클래스는
// * - 수신 버퍼에서 패킷 단위로 분리(파싱)
// * - 송신할 데이터를 패킷 포맷으로 조립(프레이밍)
// * 을 담당합니다.
// * TCP는 스트림 기반이므로, 패킷 경계를 유지하기 위해 길이 프리픽스 방식이 필수입니다.
// */
//class PacketPipeline {
//public:
//    // [len][type][payload] 패킷 파싱
//    // buf: 수신 버퍼, used: 파싱 후 소모한 바이트 수, len: 현재 버퍼에 쌓인 데이터 길이
//    // 여러 패킷이 한 번에 들어올 수 있으므로, 완성된 패킷을 모두 추출해 반환
//    std::vector<Packet> Parse(char* buf, size_t& used, size_t len) {
//        std::vector<Packet> out;
//        size_t pos = 0;
//        while (len - pos >= 4) { // 최소 헤더(2+2) 필요
//            uint16_t plen;
//            memcpy(&plen, buf + pos, 2);
//            // 비정상적으로 작은 길이(헤더 미만)나 너무 큰 값은 오류로 간주(DoS 방지)
//            if (plen < 4 || plen > BUFFER_SIZE) break;
//            if (len - pos < plen) break; // 부분 패킷: 다음 수신에서 이어서 처리
//            uint16_t type;
//            memcpy(&type, buf + pos + 2, 2);
//            Packet pkt;
//            pkt.type = type;
//            pkt.payload.assign(buf + pos + 4, buf + pos + plen);
//            out.push_back(std::move(pkt));
//            pos += plen;
//        }
//        used = pos; // 파싱에 사용한 바이트 수(남은 데이터는 앞으로 당김)
//        return out;
//    }
//    // [len][type][payload] 패킷 프레이밍
//    // Packet 구조체를 실제 송신할 바이트 배열로 변환
//    std::vector<char> Frame(const Packet& pkt) {
//        uint16_t plen = (uint16_t)(4 + pkt.payload.size());
//        std::vector<char> buf(plen);
//        memcpy(&buf[0], &plen, 2);         // 길이 필드
//        memcpy(&buf[2], &pkt.type, 2);     // 타입 필드
//        if (!pkt.payload.empty())
//            memcpy(&buf[4], pkt.payload.data(), pkt.payload.size());
//        return buf;
//    }
//};
//
//// -------------------- 버퍼 풀 --------------------
///*
// * BufferPool은 고정 크기 블록(4KB 등)을 미리 할당해 두고,
// * 세션의 수신/송신 버퍼로 임대/반납하는 구조입니다.
// * - 힙 할당/해제 비용을 줄이고, 메모리 단편화 방지
// * - 동시성 보호를 위해 mutex 사용(고급: lock-free, per-thread 캐시 가능)
// */
//class BufferPool {
//public:
//    // blockSize: 버퍼 크기, initialCount: 초기 풀 크기
//    BufferPool(size_t blockSize, size_t initialCount) : blockSize_(blockSize) {
//        for (size_t i = 0; i < initialCount; ++i)
//            pool_.push_back(new char[blockSize_]);
//    }
//    ~BufferPool() {
//        for (auto* p : pool_) delete[] p;
//    }
//    // 버퍼 임대: 풀에 남은 버퍼가 있으면 반환, 없으면 새로 할당
//    char* Allocate() {
//        std::lock_guard<std::mutex> lock(mtx_);
//        if (pool_.empty()) return new char[blockSize_];
//        char* buf = pool_.back(); pool_.pop_back();
//        return buf;
//    }
//    // 버퍼 반납: 사용이 끝난 버퍼를 풀에 다시 넣음
//    void Release(char* buf) {
//        std::lock_guard<std::mutex> lock(mtx_);
//        pool_.push_back(buf);
//    }
//private:
//    std::mutex mtx_;             // 동시성 보호
//    std::vector<char*> pool_;    // 버퍼 포인터 리스트
//    size_t blockSize_;           // 버퍼 크기
//};
