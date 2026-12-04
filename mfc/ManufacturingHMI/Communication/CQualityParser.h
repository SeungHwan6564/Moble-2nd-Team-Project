#pragma once
#include "../Models/QualityStatus.h"

// UTF-16 JSON 응답 해석. 실패하면 기존 화면 자료를 보존한다.
// 2026-10-23 최신 서버의 실제 최근60분 현황·세 공정 알림·확인 응답으로 검증했다.
// 비율과 수준은 서버가 계산하며 MFC에서는 다시 계산하지 않는다.
bool ParseQualityAlerts(const CString&, QualityAlertList&, CString& error);
bool ParseQualitySummary(const CString&, QualitySummary&, CString& error);
bool ParseQualityAcknowledgement(const CString&, const CString& expectedAlertId,
    QualityAckResponse&, CString& error);
CString QualityDefectLabel(const CString& code);
CString QualityComponentLabel(const CString& code);
CString QualitySeverityLabel(const CString& severity);
