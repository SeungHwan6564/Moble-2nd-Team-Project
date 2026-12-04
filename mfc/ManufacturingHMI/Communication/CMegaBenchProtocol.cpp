#include "pch.h"
#include "CMegaBenchProtocol.h"
#include <limits>
#include <sstream>
std::string MegaMessage::Get(const char* key) const {
    const auto it = fields.find(key);
    return it == fields.end() ? std::string{} : it->second;
}
bool MegaMessage::UInt(const char* key, std::uint32_t& value) const {
    const auto text = Get(key);
    if (text.empty()) return false;
    std::uint32_t n = 0;
    for (const char c : text) {
        if (c < '0' || c > '9' || n > ((std::numeric_limits<std::uint32_t>::max)() - (c-'0')) / 10) return false;
        n = n * 10 + (c-'0');
    }
    value = n; return true;
}
bool ValidMegaSession(const std::string& s) {
    if(s.empty()||s.size()>16||s=="BENCH_LOCAL")return false;
    for(char c:s)if(!((c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-'))return false;
    return true;
}
MegaMessage ParseMegaBenchLine(const std::string& line) {
    MegaMessage m; m.raw = line;
    if (line.size() > 2048) { m.valid=false; m.error="overlong line"; return m; }
    for (const unsigned char c : line)
        if (c < 32 || c > 126) { m.valid=false; m.error="non-ASCII line"; return m; }
    std::istringstream stream(line); std::string token;
    while (stream >> token) {
        const auto pos=token.find('=');
        if (pos==std::string::npos || pos==0) continue;
        if (!m.fields.emplace(token.substr(0,pos),token.substr(pos+1)).second) {
            m.valid=false; m.error="duplicate field"; return m;
        }
    }
    if (line.rfind("MAIN_SORTING_TEST v",0)==0) m.kind=MegaMessageKind::Boot;
    else if (line.rfind("STATUS ",0)==0) m.kind=MegaMessageKind::Status;
    else if (line.rfind("STATE=",0)==0) m.kind=MegaMessageKind::State;
    else if (line.rfind("SENSOR=",0)==0) m.kind=MegaMessageKind::Sensor;
    else if (line.rfind("INSPECT ",0)==0) m.kind=MegaMessageKind::Inspect;
    else if (line.rfind("HALT ",0)==0) m.kind=MegaMessageKind::Halt;
    else if (line.rfind("ERROR ",0)==0 || line.rfind("REJECT ",0)==0) m.kind=MegaMessageKind::Error;
    else if (line.rfind("MAIN_PWM=",0)==0) m.kind=MegaMessageKind::Output;
    else if (line.rfind("RUN_STATUS ",0)==0) m.kind=MegaMessageKind::RunStatus;
    else if (!m.fields.empty()) m.kind=MegaMessageKind::Other;
    // Firmware SESSION echo has a colon; STATUS/INSPECT values do not.
    if(line.rfind("SESSION=",0)==0 && !m.Get("SESSION").empty() && m.Get("SESSION").back()==':')
        m.fields["SESSION"].pop_back();
    std::uint32_t n=0;
    auto require=[&](bool ok) { if (!ok) { m.valid=false; m.error="missing/invalid required fields"; } };
    if (m.kind==MegaMessageKind::Status || m.kind==MegaMessageKind::State) {
        require(!m.Get("STATE").empty() && m.fields.count("SESSION") && m.UInt("PASSAGE",n));
        if (m.kind==MegaMessageKind::Status) require(!m.Get("MODE").empty() && m.UInt("REQUEST",n));
    }
    if (m.kind==MegaMessageKind::Sensor)
        require((m.Get("SENSOR")=="TOP" || m.Get("SENSOR")=="SIDE") && m.UInt("LOW",n) && n<=1);
    if (m.kind==MegaMessageKind::Other && m.fields.count("TOP_LOW"))
        require(m.UInt("TOP_LOW",n) && n<=1 && m.UInt("SIDE_LOW",n) && n<=1);
    if(line.rfind("ESTOP_PIN=",0)==0||m.fields.count("NC_OPEN")||m.fields.count("LATCH"))
        require(m.fields.size()==4&&m.UInt("ESTOP_PIN",n)&&n==26&&m.UInt("NC_OPEN",n)&&n<=1&&
            m.UInt("LATCH",n)&&n<=1&&m.Get("RESET")=="VERIFYEMPTY_THEN_RESUME");
    if (m.kind==MegaMessageKind::Output) require(m.UInt("MAIN_PWM",n) && n<=255);
    if (m.kind==MegaMessageKind::Halt) require(!m.Get("REASON").empty());
    if (m.kind==MegaMessageKind::RunStatus) {
        std::uint32_t enabled=0,input=0,passage=0;
        const auto phase=m.Get("PHASE"),session=m.Get("SESSION");
        const bool knownPhase=phase=="IDLE"||phase=="WAIT_PRODUCT"||phase=="PROCESSING"||
            phase=="AUX_FINISH_WAIT"||phase=="SENSOR_CLEAR_WAIT";
        // No optional words/extra fields: this is the exact versioned MCU report.
        std::istringstream tokens(line);std::string part;unsigned count=0;
        while(tokens>>part)++count;
        require(m.fields.size()==6&&count==7&&m.UInt("V",n)&&n==1&&
            m.UInt("ENABLED",enabled)&&enabled<=1&&m.UInt("INPUT_ALLOWED",input)&&input<=1&&
            m.UInt("PASSAGE",passage)&&(ValidMegaSession(session)||session=="BENCH_LOCAL"||session=="UNSET")&&knownPhase&&
            (enabled?(phase!="IDLE"):(phase=="IDLE"&&input==0))&&
            (!input||(enabled&&phase=="WAIT_PRODUCT"&&passage==0)));
    }
    if (m.kind==MegaMessageKind::Inspect) {
        const auto s=m.Get("SESSION"),v=m.Get("VIEW");
        bool session=!s.empty() && s.size()<=16;
        for (char c:s) session=session && ((c>='A' && c<='Z') || (c>='0' && c<='9') || c=='_' || c=='-');
        require(session && m.UInt("PASSAGE",n) && n && m.UInt("REQUEST",n) && n &&
            (v=="TOP" || v=="SIDE_LEFT_RIGHT"));
    }
    return m;
}
