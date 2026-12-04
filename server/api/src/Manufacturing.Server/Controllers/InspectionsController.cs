// 초기 측면 검사 JSON의 형식을 확인하는 검증 API다. 실제 저장은 InspectionSubmissionsController를 사용한다.
using Manufacturing.Server.DTOs;
using Microsoft.AspNetCore.Mvc;

namespace Manufacturing.Server.Controllers;

[ApiController]
[Route("api/v1/inspections")]
public sealed class InspectionsController : ControllerBase
{
    // 검증만 수행한다. DB 저장·수량 집계·장치 제어는 하지 않는다.
    [HttpPost("validate")]
    [RequestSizeLimit(16 * 1024)]
    public IActionResult Validate([FromBody] InspectionValidationRequest request)
    {
        return Ok(new
        {
            code = "VALIDATED_ONLY",
            message = "요청 형식을 확인했습니다. 실제 검출이나 DB 저장은 수행하지 않았습니다.",
            validated = true,
            saved = false,
            inspection_id = request.InspectionId,
            camera_role = request.CameraRole,
            judgment = request.Judgment,
            missing_pin_numbers = request.MissingPinNumbers,
        });
    }
}
