#pragma once
#include "CApiClient.h"
#include "../Models/ServerWorkOrder.h"
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>

bool ParseWorkOrderJson(const CString&, bool mutation, ServerWorkOrder&, CString& error);
CString WorkOrderStartJson(const CString& requestId,const CString& name,const CString& recipeToken);

// One bounded HTTP worker; callers consume immutable events on the UI thread.
class CWorkOrderClient {
public:
    ~CWorkOrderClient();
    std::uint64_t Connect(const CString& base);
    void Disconnect();
    bool Submit(const CString& operation,const CString& name=L"",const CString& recipeToken=L"",int id=0);
    bool TryPop(WorkOrderEvent&);
private:
    struct Task {CString operation,name,recipe,requestId;int id=0;};
    std::mutex m_mutex;
    std::condition_variable m_wake;
    std::thread m_worker;
    CString m_base,m_retryName,m_retryRecipe,m_retryId;
    std::uint64_t m_generation=0,m_sequence=0;
    bool m_enabled=false,m_quit=false,m_mutation=false;
    std::shared_ptr<std::atomic_bool> m_cancel;
    std::deque<Task> m_tasks;
    std::deque<WorkOrderEvent> m_events;
    void Run();
};
