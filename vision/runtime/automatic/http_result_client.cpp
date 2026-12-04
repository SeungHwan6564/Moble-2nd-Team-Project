#define NOMINMAX
#include <Windows.h>
#include <winhttp.h>
#include "http_result_client.h"
#include <stdexcept>
#include <utility>
#include <cmath>
#include <sstream>
#include <iomanip>

struct InternetHandle {
    HINTERNET value = nullptr;
    explicit InternetHandle(HINTERNET h) : value(h) { if (!h) throw std::runtime_error("WinHTTP handle creation failed"); }
    ~InternetHandle() { WinHttpCloseHandle(value); }
    InternetHandle(const InternetHandle&) = delete;
};
HttpResultClient::HttpResultClient(HttpOptions options) : options_(std::move(options)) {
    if (options_.url.empty() || options_.timeout_ms < 100 || options_.timeout_ms > 60000)
        throw std::runtime_error("API URL/timeout not configured");
    if (options_.bearer_token.find_first_of(L"\r\n") != std::wstring::npos) throw std::runtime_error("Invalid API token");
}
SendResult HttpResultClient::send(const FrozenSubmission& submission) const {
    const auto& json=submission.body;
    const auto& id=submission.request_id;
    try {
        URL_COMPONENTS parts{}; parts.dwStructSize = sizeof(parts);
        parts.dwHostNameLength = parts.dwUrlPathLength = parts.dwExtraInfoLength = parts.dwUserNameLength = parts.dwPasswordLength = DWORD(-1);
        if (!WinHttpCrackUrl(options_.url.c_str(), 0, 0, &parts)) throw std::runtime_error("Invalid API URL");
        if (parts.dwUserNameLength || parts.dwPasswordLength) throw std::runtime_error("Do not put credentials in API URL");
        std::wstring host(parts.lpszHostName, parts.dwHostNameLength);
        const bool secure = parts.nScheme == INTERNET_SCHEME_HTTPS;
        if (!secure && !(parts.nScheme == INTERNET_SCHEME_HTTP && options_.allow_http))
            throw std::runtime_error("HTTP endpoint must be explicitly enabled in config");
        std::wstring path(parts.lpszUrlPath, parts.dwUrlPathLength);
        if (parts.dwExtraInfoLength) path.append(parts.lpszExtraInfo, parts.dwExtraInfoLength);
        if (path.empty()) path = L"/";
        InternetHandle session(WinHttpOpen(L"MemoryInspection/1", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, nullptr, nullptr, 0));
        if (!WinHttpSetTimeouts(session.value, options_.timeout_ms, options_.timeout_ms, options_.timeout_ms, options_.timeout_ms))
            throw std::runtime_error("Cannot set HTTP timeouts");
        InternetHandle connection(WinHttpConnect(session.value, host.c_str(), parts.nPort, 0));
        InternetHandle request(WinHttpOpenRequest(connection.value, L"POST", path.c_str(), nullptr, WINHTTP_NO_REFERER,
                                                WINHTTP_DEFAULT_ACCEPT_TYPES, secure ? WINHTTP_FLAG_SECURE : 0));
        DWORD no_redirect = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
        if (!WinHttpSetOption(request.value, WINHTTP_OPTION_REDIRECT_POLICY, &no_redirect, sizeof(no_redirect)))
            throw std::runtime_error("Cannot disable API redirects");
        if (id.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-") != std::string::npos)
            throw std::runtime_error("Invalid idempotency key");
        std::wstring headers = L"Content-Type: multipart/form-data; boundary=" + std::wstring(submission.boundary.begin(),submission.boundary.end()) + L"\r\nIdempotency-Key: " + std::wstring(id.begin(), id.end()) + L"\r\n";
        if (!options_.bearer_token.empty()) headers += L"Authorization: Bearer " + options_.bearer_token + L"\r\n";
        if (json.size() > 16 * 1024 * 1024) throw std::runtime_error("Multipart exceeds 16MiB limit");
        if (!WinHttpSendRequest(request.value, headers.c_str(), DWORD(-1), const_cast<char*>(json.data()),
                                static_cast<DWORD>(json.size()), static_cast<DWORD>(json.size()), 0)
            || !WinHttpReceiveResponse(request.value, nullptr)) throw std::runtime_error("API network failure/timeout; result retained");
        DWORD status = 0, length = sizeof(status);
        if (!WinHttpQueryHeaders(request.value, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                 nullptr, &status, &length, nullptr)) throw std::runtime_error("Cannot read API status");
        std::string body;
        for (;;) {
            char data[4096]; DWORD read = 0;
            if (!WinHttpReadData(request.value, data, sizeof(data), &read)) throw std::runtime_error("API response read failed");
            if (!read) break;
            body.append(data, read);
            if (body.size() > 65536) throw std::runtime_error("API response too large");
        }
        if(status!=200 && status!=201) {
            std::string code;
            try { cv::FileStorage error(body,cv::FileStorage::READ|cv::FileStorage::MEMORY|cv::FileStorage::FORMAT_JSON); error["code"]>>code; } catch(...) {}
            return {false,"API HTTP "+std::to_string(status)+" "+code+"; original work order/request retained",
                    status==408||status==429||(status>=500&&status<=599),false,"",code,body};
        }
        try {
            cv::FileStorage response(body, cv::FileStorage::READ | cv::FileStorage::MEMORY | cv::FileStorage::FORMAT_JSON);
            auto truth=[](const cv::FileNode& n){ return (n.isInt()&&int(n)==1)||(n.isString()&&std::string(n)=="true"); };
            auto falsity=[](const cv::FileNode& n){ return (n.isInt()&&int(n)==0)||(n.isString()&&std::string(n)=="false"); };
            std::string code;response["code"]>>code;
            if(status==200 && code=="SUBMISSION_VALIDATED_ONLY" && truth(response["validated"])
                && falsity(response["saved"]) && falsity(response["database_checked"])) {
                for(const auto& key:{"inspection_id","request_id"}) {
                    if(!response[key].empty() && std::string(response[key])!=(std::string(key)=="inspection_id"?submission.inspection_id:submission.request_id))
                        return {false,"Validation response ID mismatch",false,false};
                }
                return {false,"Validated only: NOT saved to DB; request retained",false,true,"",code,body};
            }
            if(options_.validation_only)return {false,"Validation endpoint cannot confirm DB storage",false,false};
            std::string inspection,request_id;response["inspection_id"]>>inspection;response["request_id"]>>request_id;
            auto passage=response["passage_id"];
            double passage_id=(passage.isInt()||passage.isReal())?double(passage):0;
            bool saved=(status==201 && code=="SAVED")||(status==200 && code=="ALREADY_SAVED");
            if(saved && truth(response["saved"]) && inspection==submission.inspection_id && request_id==submission.request_id
                && passage_id>0 && passage_id<=9007199254740991.0 && std::isfinite(passage_id) && std::floor(passage_id)==passage_id) {
                std::ostringstream number; number<<std::fixed<<std::setprecision(0)<<passage_id;
                return {true,"DB storage acknowledged",false,false,number.str(),code,body};
            }
            return {false,"Storage response not confirmed: expected IDs, saved=true and passage_id",false,false};
        } catch(const std::exception&) { return {false,"Malformed API response; operator review needed",false,false}; }
    } catch (const std::exception& e) { return {false, e.what()}; }
}
