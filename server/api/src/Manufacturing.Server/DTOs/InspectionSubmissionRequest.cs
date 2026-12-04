// 실제 업로드 metadata의 구조다. 작업 번호·모델 버전과 통합 검사 결과를 함께 전달한다.
// PNG 파일은 이 JSON에 넣지 않고 multipart의 별도 파일 필드로 보낸다.
using System.ComponentModel.DataAnnotations;
using System.Text.Json.Serialization;

namespace Manufacturing.Server.DTOs;

// 업로드용 봉투. 기존 통합 v2 검증 계약은 그대로 유지한다.
[JsonUnmappedMemberHandling(JsonUnmappedMemberHandling.Disallow)]
public sealed class InspectionSubmissionRequest
{
    [Required, RegularExpression("^inspection-upload-v1$")]
    public string? ContractVersion { get; init; }

    [Required, Range(1, int.MaxValue)]
    public int? WorkOrderId { get; init; }

    [Required, StringLength(64, MinimumLength = 1)]
    public string? TopModelVersion { get; init; }

    [Required]
    public InspectionBundleRequest? Bundle { get; init; }
}
