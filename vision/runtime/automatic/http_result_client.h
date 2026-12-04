#pragma once
#include "inspection_controller.h"
#include "submission.h"
struct HttpOptions {
    std::wstring url;
    std::wstring bearer_token;
    int timeout_ms = 30000;
    bool allow_http = false;
    bool validation_only = true;
};
class HttpResultClient {
public:
    explicit HttpResultClient(HttpOptions options);
    SendResult send(const FrozenSubmission& request) const;
private:
    HttpOptions options_;
};
