#pragma once
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

namespace manual_control {
struct Request { std::string session, kind; std::uint32_t token=0, amount=0; int value=0; };
inline bool Number(const std::string& text, std::uint32_t limit, std::uint32_t& n) {
    if(text.empty())return false;n=0;
    for(char c:text){if(c<'0'||c>'9'||static_cast<unsigned>(c-'0')>limit||n>(limit-(c-'0'))/10)return false;n=n*10+(c-'0');}
    return true;
}
inline bool Payload(const std::string& text, Request& r) {
    if(text.find_first_of("\r\n\t")!=std::string::npos)return false;
    std::istringstream input(text);std::string value,amount,extra;
    if(!(input>>r.kind>>value>>amount)||(input>>extra))return false;
    const bool negative=r.kind=="AUX"&&!value.empty()&&value[0]=='-';std::uint32_t n=0;
    if(!Number(negative?value.substr(1):value,192,n)||!Number(amount,r.kind=="SERVO"?180:5000,r.amount))return false;
    if(r.kind=="SERVO"){if(n<1||n>3)return false;}
    else if((r.kind!="MAIN"&&r.kind!="AUX")||!n||!r.amount)return false;
    r.value=negative?-static_cast<int>(n):static_cast<int>(n);return true;
}
inline bool Wire(const std::string& text, Request& r) {
    if(text.find_first_of("\r\n\t")!=std::string::npos)return false;
    std::istringstream input(text);std::string command,token,kind,value,amount,extra;
    if(!(input>>command>>r.session>>token>>kind>>value>>amount)||(input>>extra)||command!="MANUAL")return false;
    if(!Number(token,UINT32_MAX,r.token)||!r.token)return false;
    return Payload(kind+" "+value+" "+amount,r);
}
}
