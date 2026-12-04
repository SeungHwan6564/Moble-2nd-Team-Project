// 초기 측면 검증용 요청 형식이다. 이 API의 NORMAL 표현과 현재 통합 규약의 PASS 표현을 구분한다.
using System.ComponentModel.DataAnnotations;
using System.Text.Json.Serialization;

namespace Manufacturing.Server.DTOs;

// MySQL 테이블 확정 전, 측면 한 채널의 결과 수신을 연습하는 임시 계약이다.
// 제품 전체의 최종 판정이나 실제 검출을 서버에서 수행하지 않는다.
[JsonUnmappedMemberHandling(JsonUnmappedMemberHandling.Disallow)]
public sealed class InspectionValidationRequest : IValidatableObject
{
    [Required(ErrorMessage = "검사 ID는 필수입니다.")]
    [RegularExpression(@"^[A-Za-z0-9_-]{1,64}$", ErrorMessage = "검사 ID는 영문·숫자·밑줄·하이픈 1~64자로 입력해 주세요.")]
    public string? InspectionId { get; init; }

    [Required(ErrorMessage = "카메라 역할은 필수입니다.")]
    [RegularExpression("^(LEFT|RIGHT)$", ErrorMessage = "현재 시험은 LEFT 또는 RIGHT 측면 결과만 지원합니다.")]
    public string? CameraRole { get; init; }

    [Required(ErrorMessage = "판정은 필수입니다.")]
    [RegularExpression("^(NORMAL|DEFECT|HOLD)$", ErrorMessage = "판정은 NORMAL·DEFECT·HOLD 중 하나여야 합니다.")]
    public string? Judgment { get; init; }

    [Required(ErrorMessage = "누락 핀 목록은 필수이며 없으면 빈 배열을 보내 주세요.")]
    [MaxLength(8, ErrorMessage = "한쪽 누락 핀은 최대 8개입니다.")]
    public List<int>? MissingPinNumbers { get; init; }

    public IEnumerable<ValidationResult> Validate(ValidationContext validationContext)
    {
        if (MissingPinNumbers is null)
            yield break;
        var field = new[]
        {
            nameof(MissingPinNumbers)
        };
        if (CameraRole is "LEFT" or "RIGHT")
        {
            int first = CameraRole == "LEFT" ? 1 : 9;
            if (MissingPinNumbers.Any(pin => pin < first || pin > first + 7))
                yield return new ValidationResult("좌측은 1~8, 우측은 9~16의 표시 핀 번호를 보내 주세요.", field);
        }

        if (MissingPinNumbers.Distinct().Count() != MissingPinNumbers.Count)
            yield return new ValidationResult("같은 핀 번호를 중복해서 보낼 수 없습니다.", field);
        if (Judgment == "NORMAL" && MissingPinNumbers.Count > 0)
            yield return new ValidationResult("정상 판정에는 누락 핀 번호가 없어야 합니다.", field);
        if (Judgment == "DEFECT" && MissingPinNumbers.Count == 0)
            yield return new ValidationResult("측면 핀 누락 불량에는 누락 번호가 필요합니다.", field);
        if (Judgment == "HOLD" && MissingPinNumbers.Count > 0)
            yield return new ValidationResult("보류 상태에서는 누락 번호를 확정하지 말고 빈 배열을 보내 주세요.", field);
    }
}
