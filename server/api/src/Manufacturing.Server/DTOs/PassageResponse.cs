// DB 조회 결과: 제품 검사 회차 한 개 → 채널별 결과 → 불량 상세 목록 순서다.
// passage_id는 제품 회차, result_id는 채널 결과 번호다. 누락 핀이 두 개여도 제품 회차는 한 개다.
namespace Manufacturing.Server.DTOs;

// DB 담당자의 기존 passage PK로 조회한다. 시험 API의 문자열 ID와 구분한다.
public sealed class PassageResponse
{
    public int PassageId { get; init; }
    public int WorkOrderId { get; init; }
    public string ComponentType { get; init; } = "";
    public string? FinalJudgment { get; init; }
    public DateTimeOffset CreatedAt { get; init; }
    public string? Source { get; init; }
    public string? ProductInspectionId { get; init; }
    public List<InspectionResultResponse> Results { get; } = [];
}

public sealed class InspectionResultResponse
{
    // 내부 집계 검증용 출처. 기존 단건·이력 응답 계약은 확장하지 않는다.
    [System.Text.Json.Serialization.JsonIgnore]
    public string? Source { get; init; }
    public int ResultId { get; init; }
    public string Position { get; init; } = "";
    public string InspectionItem { get; init; } = "";
    public string Judgment { get; init; } = "";
    public string CriteriaVersion { get; init; } = "";
    public string? ImagePath { get; init; }
    public DateTimeOffset InspectedAt { get; init; }
    public List<DefectResponse> Defects { get; } = [];
}

public sealed class DefectResponse
{
    public int DefectId { get; init; }
    public string DefectType { get; init; } = "";
    public string? Location { get; init; }
    public int? PinNumber { get; init; }
}
