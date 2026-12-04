#pragma once
#include <afxstr.h>
#include <atomic>
#include <vector>

struct ApiResponse
{
    bool success = false;
    int statusCode = 0; // 0 = no HTTP response, never fabricated 200.
    CString body;
    CString error;
    std::vector<BYTE> bytes;
    CString contentType;
    DWORD transportError = 0;
};

// Bounded request adapter over native asynchronous WinHTTP callbacks.
// This interface waits on the worker; never call it from the UI thread.
class CApiClient
{
public:
    void SetTimeouts(unsigned operationMs,unsigned totalMs);
    void SetBaseUrl(const CString& url);
    const CString& BaseUrl() const;
    static bool ValidateBaseUrl(const CString& url, CString& error);
    ApiResponse CheckHealth(const std::atomic_bool* cancelled = nullptr);
    ApiResponse Get(const CString& path, const std::atomic_bool* cancelled = nullptr);
    ApiResponse GetBinary(const CString& path, const std::atomic_bool* cancelled = nullptr);
    ApiResponse Post(const CString& path, const CString& jsonBody, const std::atomic_bool* cancelled = nullptr);

private:
    DWORD m_timeoutMs=1000;ULONGLONG m_totalMs=5000;
    CString m_baseUrl = L"http://127.0.0.1:5000"; // Suggested local development URL only.
    ApiResponse Request(const CString& path, bool binary, const std::atomic_bool* cancelled, const CString* jsonBody = nullptr);
};
