#pragma once
#include "CApiClient.h"
#include <future>
#include <memory>
#include <cstdint>

struct RecentInspectionItem {
    std::int64_t passage=0;
    CString inspectionId,component,execution,judgment,createdAt,createdKst;
};
struct RecentInspectionList { CString generatedAt; std::vector<RecentInspectionItem> items; };
bool ParseRecentInspections(const CString&,RecentInspectionList&,CString& error);
struct RecentInspectionEvent {
    std::uint64_t generation=0;
    bool success=false;int status=0;DWORD transportError=0;
    CString error;std::shared_ptr<const RecentInspectionList> list;
};
// UI-thread owner; a single bounded HTTP worker, no queue of overlapping polls.
class CRecentInspectionReader {
public:
    ~CRecentInspectionReader(){Cancel();}
    bool Request(const CString& base,std::uint64_t generation,unsigned timeoutMs=3000);
    void Cancel(){if(m_cancel)m_cancel->store(true);}
    bool TryPop(RecentInspectionEvent&);
    bool Busy() const {return m_result.valid();}
private:
    std::shared_ptr<std::atomic_bool> m_cancel;
    std::future<RecentInspectionEvent> m_result;
};
