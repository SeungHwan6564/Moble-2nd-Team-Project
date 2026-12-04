#pragma once
#include "payload.h"
#include <map>

std::string new_uuid();
bool is_uuid32(const std::string&);
struct FrozenSubmission {
    std::string inspection_id, request_id, metadata, boundary;
    std::map<std::string, std::vector<unsigned char>> images;
    std::string body; // 바이너리 PNG 포함. 최초 작성 후 절대로 갱신하지 않는다.
};
FrozenSubmission build_submission(const CycleResult&);
