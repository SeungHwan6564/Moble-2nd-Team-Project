// 검사 PC와 서버가 공유하는 통합 JSON 규약 v2다. 제품 한 개에 세 채널의 상태를 묶는다.
// inspection_id는 제품 검사 UUID, request_id는 전송 요청 UUID다. 재전송에서는 두 값과 원본 결과를 유지한다.
using System.ComponentModel.DataAnnotations;
using System.Text.Json.Serialization;

namespace Manufacturing.Server.DTOs;

[JsonUnmappedMemberHandling(JsonUnmappedMemberHandling.Disallow)]
public sealed class InspectionBundleRequest
{
    [Required(ErrorMessage = "규약 버전은 필수입니다.")]
    [Range(2, 2, ErrorMessage = "현재 통합 규약 버전은 2입니다.")]
    public int? SchemaVersion { get; init; }

    [Required(ErrorMessage = "제품 검사 ID는 필수입니다.")]
    [RegularExpression("^[0-9a-f]{32}$", ErrorMessage = "제품 검사 ID는 소문자 32자리 UUID 형식입니다.")]
    public string? InspectionId { get; init; }

    [Required(ErrorMessage = "전송 요청 ID는 필수입니다.")]
    [RegularExpression("^[0-9a-f]{32}$", ErrorMessage = "전송 요청 ID는 소문자 32자리 UUID 형식입니다.")]
    public string? RequestId { get; init; }

    [Required(ErrorMessage = "제품 종류는 필수입니다.")]
    [RegularExpression("^(MCP3008|CAMERA_MODULE|UNKNOWN)$", ErrorMessage = "지원하는 제품 종류를 확인해 주세요.")]
    public string? ComponentType { get; init; }
    // MCU 전송 규약 합의 전의 선택 연결 정보다. 서버가 공정 회차를 생성하지 않는다.
    public ProcessContextRequest? ProcessContext { get; init; }

    [Required(ErrorMessage = "카메라 결과는 필수입니다.")]
    [MinLength(3, ErrorMessage = "TOP·LEFT·RIGHT 결과를 모두 보내 주세요.")]
    [MaxLength(3, ErrorMessage = "카메라 결과는 세 개여야 합니다.")]
    public List<CameraInspectionRequest?>? Cameras { get; init; }
}

[JsonUnmappedMemberHandling(JsonUnmappedMemberHandling.Disallow)]
public sealed class CameraInspectionRequest
{
    [Required(ErrorMessage = "카메라 역할은 필수입니다.")]
    [RegularExpression("^(TOP|LEFT|RIGHT)$", ErrorMessage = "카메라 역할은 TOP·LEFT·RIGHT입니다.")]
    public string? Position { get; init; }

    [Required(ErrorMessage = "검사 상태는 필수입니다.")]
    [RegularExpression("^(PASS|DEFECT|HOLD|ERROR|PENDING|NOT_REQUIRED)$", ErrorMessage = "검사 상태 값을 확인해 주세요.")]
    public string? Status { get; init; }

    [StringLength(64, ErrorMessage = "검사 기준 버전은 64자 이내입니다.")]
    public string? CriteriaVersion { get; init; }

    [StringLength(40, ErrorMessage = "검사 시각은 시간대를 포함한 ISO 8601 형식입니다.")]
    public string? InspectedAt { get; init; }

    [StringLength(1024, ErrorMessage = "사진 경로는 1024자 이내입니다.")]
    public string? ImagePath { get; init; }

    [StringLength(500, ErrorMessage = "사유는 500자 이내입니다.")]
    public string? Reason { get; init; }

    [Required(ErrorMessage = "불량 목록은 필수이며 없으면 빈 배열을 보내 주세요.")]
    [MaxLength(8, ErrorMessage = "카메라별 불량 상세는 최대 8개입니다.")]
    public List<BundleDefectRequest?>? Defects { get; init; }
}

[JsonUnmappedMemberHandling(JsonUnmappedMemberHandling.Disallow)]
public sealed class BundleDefectRequest
{
    [Required(ErrorMessage = "불량 종류는 필수입니다.")]
    [RegularExpression("^(MCP_PIN_MISSING|MCP_LABEL_MISSING|CAM_LENS_MISSING)$", ErrorMessage = "불량 종류 값을 확인해 주세요.")]
    public string? DefectType { get; init; }
    public int? PinNumber { get; init; }
}

[JsonUnmappedMemberHandling(JsonUnmappedMemberHandling.Disallow)]
public sealed class ProcessContextRequest
{
    [Required(ErrorMessage = "MCU 부팅 세션은 필수입니다.")]
    [RegularExpression("^[A-Za-z0-9_-]{1,64}$", ErrorMessage = "MCU 세션은 영문·숫자·밑줄·하이픈 1~64자입니다.")]
    public string? McuBootSession { get; init; }

    [Required(ErrorMessage = "MCU 회차 순번은 필수입니다.")]
    public uint? McuPassageSequence { get; init; }
}
