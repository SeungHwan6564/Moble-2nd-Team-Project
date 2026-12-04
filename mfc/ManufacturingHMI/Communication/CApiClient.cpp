#include "pch.h"
#include <climits>
#include "CApiClient.h"
#include "CInspectionParser.h"
#include <winhttp.h>
#include <array>
#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#pragma comment(lib, "winhttp.lib")

namespace
{
    constexpr DWORD DefaultTimeoutMs = 1000;
    constexpr ULONGLONG DefaultDeadlineMs = 5000;
    constexpr size_t JsonLimit = 1024 * 1024;
    constexpr size_t ImageLimit = 12 * 1024 * 1024;
    struct InternetHandle
    {
        HINTERNET value = nullptr;
        explicit InternetHandle(HINTERNET handle) : value(handle) {}
        ~InternetHandle() { if (value) WinHttpCloseHandle(value); }
        InternetHandle(const InternetHandle&) = delete;
        InternetHandle& operator=(const InternetHandle&) = delete;
    };
    struct Origin { CString host; INTERNET_PORT port = 0; bool secure = false; };
    struct AsyncState
    {
        DWORD timeoutMs=DefaultTimeoutMs;ULONGLONG totalMs=DefaultDeadlineMs;
        std::mutex mutex;
        std::condition_variable ready;
        DWORD expected = 0, error = 0, read = 0;
        bool done = false;
        // Pending async reads retain this buffer through HANDLE_CLOSING, even after cancellation.
        std::array<BYTE, 16384> buffer{};
        std::vector<char> outgoing; // POST payload also survives asynchronous cancellation/handle closing.
        void Begin(DWORD notification)
        {
            std::lock_guard<std::mutex> lock(mutex);
            expected = notification; error = read = 0; done = false;
        }
    };
    void CALLBACK OnHttpStatus(HINTERNET, DWORD_PTR context, DWORD status, void* info, DWORD length)
    {
        if (!context) return;
        auto* held = reinterpret_cast<std::shared_ptr<AsyncState>*>(context);
        auto state = *held;
        if (status == WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING)
        { delete held; return; } // Last notification for this request handle.
        std::lock_guard<std::mutex> lock(state->mutex);
        if (status == WINHTTP_CALLBACK_STATUS_REQUEST_ERROR)
        {
            state->error = info && length >= sizeof(WINHTTP_ASYNC_RESULT)
                ? static_cast<WINHTTP_ASYNC_RESULT*>(info)->dwError : ERROR_WINHTTP_INTERNAL_ERROR;
            state->done = true;
        }
        else if (status == state->expected)
        {
            if (status == WINHTTP_CALLBACK_STATUS_READ_COMPLETE) state->read = length;
            state->done = true;
        }
        if (state->done) state->ready.notify_all();
    }
    bool WaitForHttp(const std::shared_ptr<AsyncState>& state, const std::atomic_bool* cancelled,
        ULONGLONG started, ApiResponse& response)
    {
        const auto operationStarted = GetTickCount64();
        std::unique_lock<std::mutex> lock(state->mutex);
        for (;;)
        {
            if (cancelled && cancelled->load())
            { response.transportError = ERROR_CANCELLED; response.error = L"요청 취소"; return false; }
            if (GetTickCount64() - started >= state->totalMs || GetTickCount64() - operationStarted >= state->timeoutMs)
            { response.transportError = ERROR_WINHTTP_TIMEOUT; response.error = L"서버 연결 / 응답 제한 시간 초과"; return false; }
            if (state->done)
            {
                if (!state->error) return true;
                response.transportError = state->error;
                response.error.Format(L"HTTP 전송 실패 (Windows 오류 %lu)", state->error);
                return false;
            }
            state->ready.wait_for(lock, std::chrono::milliseconds(20));
        }
    }
    bool ParseOrigin(const CString& input, Origin& origin, CString& error)
    {
        CString url(input); url.Trim();
        for (int i = 0; i < url.GetLength(); ++i)
            if (url[i] <= L' ' || url[i] == L'\\')
            { error = L"서버 주소에 공백 또는 잘못된 문자가 있습니다."; return false; }
        URL_COMPONENTS parts{}; parts.dwStructSize = sizeof(parts);
        parts.dwSchemeLength = parts.dwHostNameLength = parts.dwUserNameLength =
            parts.dwPasswordLength = parts.dwUrlPathLength = parts.dwExtraInfoLength = static_cast<DWORD>(-1);
        if (!WinHttpCrackUrl(url, url.GetLength(), 0, &parts) ||
            (parts.nScheme != INTERNET_SCHEME_HTTP && parts.nScheme != INTERNET_SCHEME_HTTPS) ||
            !parts.dwHostNameLength || parts.dwUserNameLength || parts.dwPasswordLength ||
            parts.dwExtraInfoLength || (parts.dwUrlPathLength && CString(parts.lpszUrlPath, parts.dwUrlPathLength) != L"/"))
        { error = L"서버 기본 주소를 http://서버IP:포트 형식으로 입력해 주세요. 경로·계정은 넣지 않습니다."; return false; }
        origin.host = CString(parts.lpszHostName, parts.dwHostNameLength);
        if (origin.host == L"0.0.0.0" || origin.host == L"::" || origin.host == L"[::]")
        { error = L"0.0.0.0은 접속 주소가 아닙니다. 서버 PC의 실제 IP를 입력해 주세요."; return false; }
        origin.port = parts.nPort; origin.secure = parts.nScheme == INTERNET_SCHEME_HTTPS;
        return true;
    }
    bool SafeRelativePath(const CString& path)
    {
        if (path.IsEmpty() || path[0] != L'/' || path.Left(2) == L"//") return false;
        for (int i = 0; i < path.GetLength(); ++i)
            if (path[i] < L' ' || path[i] == L'\\' || path[i] == L'#') return false;
        return true;
    }
    CString Header(HINTERNET request, DWORD kind)
    {
        DWORD bytes = 0;
        WinHttpQueryHeaders(request, kind, WINHTTP_HEADER_NAME_BY_INDEX, nullptr, &bytes, WINHTTP_NO_HEADER_INDEX);
        if (!bytes || GetLastError() != ERROR_INSUFFICIENT_BUFFER) return CString();
        std::vector<wchar_t> buffer(bytes / sizeof(wchar_t) + 1);
        if (!WinHttpQueryHeaders(request, kind, WINHTTP_HEADER_NAME_BY_INDEX, buffer.data(), &bytes, WINHTTP_NO_HEADER_INDEX)) return CString();
        return CString(buffer.data());
    }
    bool IsCancelled(const std::atomic_bool* cancelled) { return cancelled && cancelled->load(); }
}

void CApiClient::SetBaseUrl(const CString& url) { m_baseUrl = url; m_baseUrl.Trim(); }
const CString& CApiClient::BaseUrl() const { return m_baseUrl; }
bool CApiClient::ValidateBaseUrl(const CString& url, CString& error)
{ Origin origin; error.Empty(); return ParseOrigin(url, origin, error); }
ApiResponse CApiClient::CheckHealth(const std::atomic_bool* cancelled) { return Get(L"/api/v1/health", cancelled); }
ApiResponse CApiClient::Get(const CString& path, const std::atomic_bool* cancelled) { return Request(path, false, cancelled); }
ApiResponse CApiClient::GetBinary(const CString& path, const std::atomic_bool* cancelled) { return Request(path, true, cancelled); }
ApiResponse CApiClient::Post(const CString& path, const CString& body, const std::atomic_bool* cancelled)
{
    bool allowed=path==L"/api/v1/work-orders/start";
    const CString prefix=L"/api/v1/work-orders/",suffix=L"/finish";
    if(path.Left(prefix.GetLength())==prefix&&path.Right(suffix.GetLength())==suffix){
        const auto id=path.Mid(prefix.GetLength(),path.GetLength()-prefix.GetLength()-suffix.GetLength());
        allowed=!id.IsEmpty()&&id[0]!=L'0'&&id.FindOneOf(L"0123456789")>=0;
        for(int i=0;i<id.GetLength();++i)if(id[i]<L'0'||id[i]>L'9')allowed=false;
        if(_wcstoi64(id,nullptr,10)>INT_MAX)allowed=false;
    }
    const CString qualityPrefix=L"/api/v1/quality/alerts/",qualitySuffix=L"/acknowledgements";
    if(path.Left(qualityPrefix.GetLength())==qualityPrefix&&path.Right(qualitySuffix.GetLength())==qualitySuffix){
        const auto id=path.Mid(qualityPrefix.GetLength(),path.GetLength()-qualityPrefix.GetLength()-qualitySuffix.GetLength());
        allowed=!id.IsEmpty()&&id.GetLength()<=10&&id[0]!=L'0';
        for(int i=0;i<id.GetLength();++i)if(id[i]<L'0'||id[i]>L'9')allowed=false;
        if(_wcstoi64(id,nullptr,10)>INT_MAX)allowed=false;
    }
    if(!allowed){ApiResponse r;r.error=L"허용된 작업 시작/종료 또는 품질 알림 확인 경로가 아닙니다.";return r;}
    return Request(path,false,cancelled,&body);
}

ApiResponse CApiClient::Request(const CString& path, bool binary, const std::atomic_bool* cancelled, const CString* jsonBody)
{
    const DWORD TimeoutMs=m_timeoutMs;
    ApiResponse response;
    Origin origin;
    if (!ParseOrigin(m_baseUrl, origin, response.error)) return response;
    if (!SafeRelativePath(path))
    { response.error = L"같은 API 서버의 / 로 시작하는 상대 경로만 조회할 수 있습니다."; return response; }
    const auto started = GetTickCount64();
    const auto abort = [&]()
    {
        if (IsCancelled(cancelled)) { response.transportError = ERROR_CANCELLED; response.error = L"요청 취소"; return true; }
        if (GetTickCount64() - started >= m_totalMs)
        { response.transportError = ERROR_WINHTTP_TIMEOUT; response.error = L"서버 응답 제한 시간 초과"; return true; }
        return false;
    };
    const auto failed = [&](const wchar_t* stage)
    {
        response.transportError = GetLastError();
        if (IsCancelled(cancelled)) { response.transportError = ERROR_CANCELLED; response.error = L"요청 취소"; }
        else if (response.transportError == ERROR_WINHTTP_TIMEOUT) response.error = L"서버 연결 / 응답 시간 초과";
        else response.error.Format(L"%s 실패 (Windows 오류 %lu)", stage, response.transportError);
    };
    if (abort()) return response;
    InternetHandle session(WinHttpOpen(L"ManufacturingHMI/1.0", WINHTTP_ACCESS_TYPE_NO_PROXY,
        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, WINHTTP_FLAG_ASYNC));
    if (!session.value) { failed(L"HTTP 초기화"); return response; }
    if (!WinHttpSetTimeouts(session.value, TimeoutMs, TimeoutMs, TimeoutMs, TimeoutMs))
    { failed(L"HTTP 제한 시간 설정"); return response; }
    DWORD retries = 0;
    WinHttpSetOption(session.value, WINHTTP_OPTION_CONNECT_RETRIES, &retries, sizeof(retries));
    InternetHandle connection(WinHttpConnect(session.value, origin.host, origin.port, 0));
    if (!connection.value) { failed(L"서버 연결"); return response; }
    InternetHandle request(WinHttpOpenRequest(connection.value, jsonBody ? L"POST" : L"GET", path, nullptr,
        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, origin.secure ? WINHTTP_FLAG_SECURE : 0));
    if (!request.value) { failed(L"GET 요청 생성"); return response; }
    if (!WinHttpSetTimeouts(request.value, TimeoutMs, TimeoutMs, TimeoutMs, TimeoutMs))
    { failed(L"요청 제한 시간 설정"); return response; }
    DWORD headerTimeout = TimeoutMs;
    if (!WinHttpSetOption(request.value, WINHTTP_OPTION_RECEIVE_RESPONSE_TIMEOUT, &headerTimeout, sizeof(headerTimeout)))
    { failed(L"응답 헤더 제한 시간 설정"); return response; }
    const auto state = std::make_shared<AsyncState>();
    state->timeoutMs=m_timeoutMs;state->totalMs=m_totalMs;
    auto* heldState = new std::shared_ptr<AsyncState>(state);
    DWORD_PTR context = reinterpret_cast<DWORD_PTR>(heldState);
    if (!WinHttpSetOption(request.value, WINHTTP_OPTION_CONTEXT_VALUE, &context, sizeof(context)))
    { delete heldState; failed(L"HTTP 작업 상태 설정"); return response; }
    const DWORD notifications = WINHTTP_CALLBACK_FLAG_SENDREQUEST_COMPLETE | WINHTTP_CALLBACK_FLAG_HEADERS_AVAILABLE |
        WINHTTP_CALLBACK_FLAG_READ_COMPLETE | WINHTTP_CALLBACK_FLAG_REQUEST_ERROR | WINHTTP_CALLBACK_FLAG_HANDLES;
    if (WinHttpSetStatusCallback(request.value, OnHttpStatus, notifications, 0) == WINHTTP_INVALID_STATUS_CALLBACK)
    { delete heldState; failed(L"HTTP 비동기 처리 설정"); return response; }
    // Never silently redirect an image request to another server or send credentials.
    DWORD disable = WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION;
    if (!WinHttpSetOption(request.value, WINHTTP_OPTION_DISABLE_FEATURE, &disable, sizeof(disable)))
    { failed(L"HTTP 요청 옵션"); return response; }
    const wchar_t* accept = binary ? L"Accept: image/jpeg, image/png, image/bmp\r\nCache-Control: no-cache\r\n"
        : L"Accept: application/json\r\nContent-Type: application/json; charset=utf-8\r\nCache-Control: no-cache\r\n";
    if(jsonBody&&!jsonBody->IsEmpty()){
        const auto count=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,*jsonBody,jsonBody->GetLength(),nullptr,0,nullptr,nullptr);
        if(count<=0||count>8192){response.error=L"작업 JSON UTF-8/크기 오류";return response;}
        state->outgoing.resize(count);WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,*jsonBody,jsonBody->GetLength(),state->outgoing.data(),count,nullptr,nullptr);
    }
    if (abort()) return response;
    state->Begin(WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE);
    if (!WinHttpSendRequest(request.value, accept, static_cast<DWORD>(-1), state->outgoing.empty()?WINHTTP_NO_REQUEST_DATA:state->outgoing.data(), static_cast<DWORD>(state->outgoing.size()), static_cast<DWORD>(state->outgoing.size()), context))
    { failed(L"GET 전송"); return response; }
    if (!WaitForHttp(state, cancelled, started, response)) return response;
    state->Begin(WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE);
    if (!WinHttpReceiveResponse(request.value, nullptr)) { failed(L"HTTP 응답 수신"); return response; }
    if (!WaitForHttp(state, cancelled, started, response)) return response;
    DWORD status = 0, statusBytes = sizeof(status);
    if (!WinHttpQueryHeaders(request.value, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
        WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusBytes, WINHTTP_NO_HEADER_INDEX))
    { failed(L"HTTP 상태 코드 조회"); return response; }
    response.statusCode = static_cast<int>(status);
    response.contentType = Header(request.value, WINHTTP_QUERY_CONTENT_TYPE);
    const size_t limit = binary ? ImageLimit : JsonLimit;
    const CString lengthHeader = Header(request.value, WINHTTP_QUERY_CONTENT_LENGTH);
    if (!lengthHeader.IsEmpty() && _wcstoui64(lengthHeader, nullptr, 10) > limit)
    { response.error = L"서버 응답 크기 제한 초과"; return response; }
    std::vector<BYTE> body;
    for (;;)
    {
        if (abort()) return response;
        state->Begin(WINHTTP_CALLBACK_STATUS_READ_COMPLETE);
        if (!WinHttpReadData(request.value, state->buffer.data(), static_cast<DWORD>(state->buffer.size()), nullptr))
        { failed(L"응답 본문 수신"); return response; }
        if (!WaitForHttp(state, cancelled, started, response)) return response;
        const DWORD read = state->read;
        if (!read) break;
        if (body.size() + read > limit) { response.error = L"서버 응답 크기 제한 초과"; return response; }
        body.insert(body.end(), state->buffer.data(), state->buffer.data() + read);
    }
    if (binary) response.bytes = std::move(body);
    else if (!body.empty())
    {
        const int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
            reinterpret_cast<const char*>(body.data()), static_cast<int>(body.size()), nullptr, 0);
        if (!count) { response.error = L"응답 JSON이 올바른 UTF-8 형식이 아닙니다."; return response; }
        wchar_t* text = response.body.GetBuffer(count);
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, reinterpret_cast<const char*>(body.data()),
            static_cast<int>(body.size()), text, count);
        response.body.ReleaseBuffer(count);
        if (!response.body.IsEmpty() && response.body[0] == 0xFEFF) response.body.Delete(0);
    }
    if (status != 200 && !(jsonBody && status == 201))
    {
        response.error.Format(L"HTTP %lu · 서버 응답을 확인해 주세요.", status);
        if (!binary)
        {
            const CString detail = ApiServerErrorLabel(response.body);
            if (!detail.IsEmpty()) response.error += L" " + detail;
        }
        return response;
    }
    CString media = response.contentType; media.MakeLower();
    if (!binary && media.Find(L"application/json") < 0 && media.Find(L"+json") < 0)
    { response.error = L"JSON 응답이 아닙니다. 서버 주소와 API 경로를 확인해 주세요."; return response; }
    if (binary && media.Find(L"image/") != 0)
    { response.bytes.clear(); response.error = L"이미지 형식의 HTTP 응답이 아닙니다."; return response; }
    if (binary && response.bytes.empty()) { response.error = L"이미지 응답 본문이 비어 있습니다."; return response; }
    response.success = true;
    return response;
}

void CApiClient::SetTimeouts(unsigned operationMs,unsigned totalMs){m_timeoutMs=(std::max)(100u,(std::min)(30000u,operationMs));m_totalMs=(std::max)(static_cast<ULONGLONG>(m_timeoutMs),(std::min)(60000ULL,static_cast<ULONGLONG>(totalMs)));}
