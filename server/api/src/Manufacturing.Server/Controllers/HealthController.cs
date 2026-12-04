// 서버 프로세스의 실행 상태를 응답한다. DB 연결·저장 가능 여부는 별도 시험해야 한다.
using Manufacturing.Server.DTOs;
using Manufacturing.Server.Data;
using Microsoft.AspNetCore.Mvc;

namespace Manufacturing.Server.Controllers;

[ApiController]
[Route("api/v1/health")]
public sealed class HealthController(InspectionDatabase database) : ControllerBase
{
    // HTTP 200은 서버가 응답했다는 뜻이며 DB 준비 완료를 의미하지 않는다.
    [HttpGet]
    public ActionResult<HealthResponse> Get()
    {
        return Ok(new HealthResponse { Message = database.IsConfigured ? "서버가 실행 중입니다. DB 접속 정보가 있으며 실제 연결은 DB 상태 API에서 확인해 주세요." : "서버가 실행 중입니다. MySQL 접속 정보가 아직 설정되지 않았습니다.", Database = new DatabaseStatus { Status = database.IsConfigured ? "NOT_CHECKED" : "NOT_CONFIGURED" } });
    }
}
