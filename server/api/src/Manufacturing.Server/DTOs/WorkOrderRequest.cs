// 생산 작업 API의 요청·응답 형식이다. DB가 만든 work_order_id에 여러 제품 회차가 연결된다.
// 시작 request_id는 중복 작업 생성을 막는 UUID이며 제품 검사 전송 request_id와 용도가 다르다.
using System.ComponentModel.DataAnnotations;
using System.Text.Json.Serialization;

namespace Manufacturing.Server.DTOs;

[JsonUnmappedMemberHandling(JsonUnmappedMemberHandling.Disallow)]
public sealed class WorkOrderStartRequest
{
    [Required(ErrorMessage = "작업 시작 요청 ID가 필요합니다.")]
    [RegularExpression("^[0-9a-f]{32}$", ErrorMessage = "요청 ID는 소문자32자리 UUID입니다.")]
    public string? RequestId { get; init; }

    [Required(ErrorMessage = "작업 이름이 필요합니다.")]
    [StringLength(100, ErrorMessage = "작업 이름은100자 이내입니다.")]
    public string? Name { get; init; }

    [StringLength(64, ErrorMessage = "레시피 버전은64자 이내입니다.")]
    public string? RecipeVersion { get; init; }
}

public sealed record WorkOrderResponse(
    int WorkOrderId,
    string Name,
    string? RecipeVersion,
    string Status,
    DateTimeOffset StartedAt,
    DateTimeOffset? EndedAt,
    DateTimeOffset CreatedAt
);
public sealed record WorkOrderMutationResponse(string Code, bool Saved, WorkOrderResponse WorkOrder);
