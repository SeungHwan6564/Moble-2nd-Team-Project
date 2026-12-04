// Repository와 Service 사이에서 전달하는 DB 조회·쓰기 자료다. HTTP 요청/응답 DTO와 구분한다.
// 상태 판단은 Service가 하고, Repository는 이 결정에 필요한 행을 읽거나 결정된 값을 기록한다.
using Manufacturing.Server.DTOs;

namespace Manufacturing.Server.Data;

public sealed record QualityRuleRecord(int Id, string PayloadHash, bool Enabled);
public sealed record QualityAlertRecord(int Id, string Status, string Severity, QualityAlertSnapshot Snapshot);
public sealed record QualityActionRecord(int AlertId, string PayloadHash);
public sealed record QualityAlertWrite(int RuleId, string RuleKey, int? ExistingId, bool Upgrade,
    string Severity, decimal Threshold, string Title, string Message, string Guide,
    QualityAlertSnapshot Snapshot, DateTimeOffset Now);
