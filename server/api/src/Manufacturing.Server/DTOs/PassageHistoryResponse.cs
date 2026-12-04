// 목록·CSV 모두 제품 회차 단위다. 핀 상세를 목록 행이나 제품 수로 중복 집계하지 않는다.
namespace Manufacturing.Server.DTOs;

public sealed record HistoryImage(string CameraRole, string? ImageUrl);
public sealed record PassageHistoryItem(
    int PassageId, int WorkOrderId, string InspectionId, string? ProductInspectionId,
    string? Source, string ComponentType, DateTimeOffset CreatedAt, string ExecutionStatus,
    string? FinalJudgment, string? RawFinalJudgment, string[] DefectCodes,
    int[] MissingPinNumbers, IReadOnlyList<HistoryImage> Images);
public sealed record PassageHistoryResponse(
    string DataSource, DateTimeOffset GeneratedAt, string TimeBasis, string Timezone,
    string FromDate, string ToDate, string SourceFilter, int SnapshotMaxPassageId,
    int Page, int PageSize, int TotalCount, bool HasNext, IReadOnlyList<PassageHistoryItem> Items);

// 실제 UUID/출처는 DB 열에서 읽고 표시용 passage:번호와 구분한다.
public sealed record HistoryPassage(PassageResponse Passage, string? Source, string? ProductInspectionId);
public sealed record HistoryRead(int SnapshotMaxPassageId, IReadOnlyList<HistoryPassage> Passages);
