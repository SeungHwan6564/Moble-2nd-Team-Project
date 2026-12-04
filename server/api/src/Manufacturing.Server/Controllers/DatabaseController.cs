// DB 연결과 SELECT 1 실행 여부를 확인하는 API다. 전체 테이블·쓰기 권한 검증은 아니다.
using Manufacturing.Server.Data;
using Manufacturing.Server.Services;
using Microsoft.AspNetCore.Mvc;

namespace Manufacturing.Server.Controllers;

[ApiController]
[Route("api/v1/database")]
public sealed class DatabaseController(InspectionQueryService service) : ControllerBase
{
    [HttpGet("health")]
    public async Task<IActionResult> GetHealth(CancellationToken cancellationToken)
    {
        try
        {
            await service.CheckConnectionAsync(cancellationToken);
            return Ok(new
            {
                engine = "mysql",
                status = "CONNECTED",
                message = "MySQL 연결과 SELECT 1을 확인했습니다. 저장 권한·검사 스키마·이미지 보관 상태는 별도 저장 시험으로 확인해 주세요.",
                schema_verified = false,
                ready_for_inspections = false
            });
        }
        catch (DatabaseAccessException error)
        {
            return StatusCode(503, new { code = "DATABASE_UNAVAILABLE", status = error.Status, message = error.Message });
        }
    }
}
