#pragma once
#include"stdafx.h"

enum class IOType {
    None,
    Accept,
    Recv,
    Send,
    Disconnect
};

struct OverlappedEx {
    OVERLAPPED overlapped;
    IOType type;
};