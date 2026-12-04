// 운전 화면의 선택 목록이다. 제품당 1항목이며 상세·사진은 기존 회차 API에서 조회한다.
namespace Manufacturing.Server.DTOs;

public sealed record MfcRecentInspectionsResponse(
    string DataSource, string SourceFilter, int Limit, int Count, string Sort,
    string TimeBasis, DateTimeOffset GeneratedAt, IReadOnlyList<MfcRecentInspectionItem> Items);

public sealed record MfcRecentInspectionItem(
    int PassageId, string InspectionId, string ComponentType, string ExecutionStatus,
    string? FinalJudgment, DateTimeOffset CreatedAt);
