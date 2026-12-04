#pragma once
#include <cstdint>
#include <map>
#include <string>
enum class MegaMessageKind { Unknown, Boot, Status, State, Sensor, Inspect, Halt, Error, Output, Other, RunStatus };
struct MegaRequestContext {
    std::uint64_t connection = 0;
    std::string session, view;
    std::uint32_t passage = 0, request = 0;
    bool valid = false;
};
struct MegaMessage {
    MegaMessageKind kind = MegaMessageKind::Unknown;
    std::string raw, error;
    std::map<std::string, std::string> fields;
    bool valid = true;
    std::string Get(const char*) const;
    bool UInt(const char*, std::uint32_t&) const;
};
// Existing firmware ASCII text, not JSON or a newly imposed MCU wire contract.
MegaMessage ParseMegaBenchLine(const std::string&);
bool ValidMegaSession(const std::string&);
