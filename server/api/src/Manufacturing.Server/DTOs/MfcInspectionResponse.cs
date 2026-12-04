// MFC가 표시할 검사 결과 형식이다. data_source로 실제 DB 결과와 시험 결과를 구분한다.
// image_url은 별도로 이미지를 요청할 API 주소이며 이미지 바이트 자체가 아니다.
namespace Manufacturing.Server.DTOs;

public sealed record MfcInspectionResponse(
    string DataSource,
    string InspectionId,
    int? PassageId,
    string ComponentType,
    string ExecutionStatus,
    string? FinalJudgment,
    IReadOnlyList<MfcCameraResponse> Cameras
);
public sealed record MfcCameraResponse(
    string CameraRole,
    string Status,
    int[] MissingPinNumbers,
    string[] DefectCodes,
    string? ImageUrl,
    DateTimeOffset? InspectedAt,
    string? Reason
);
