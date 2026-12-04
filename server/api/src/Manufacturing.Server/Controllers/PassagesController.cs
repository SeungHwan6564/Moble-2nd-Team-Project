// DB에 저장된 제품 검사 회차를 조회한다. DB 판정 코드와 상세 구조를 그대로 제공한다.
using Manufacturing.Server.Data;
using Manufacturing.Server.Services;
using Microsoft.AspNetCore.Mvc;

namespace Manufacturing.Server.Controllers;

[ApiController]
[Route("api/v1/passages")]
public sealed class PassagesController(InspectionQueryService service) : ControllerBase
{
    [HttpGet("{passageId:int}")]
    public async Task<IActionResult> Get(int passageId, CancellationToken cancellationToken)
    {
        if (passageId <= 0)
            return BadRequest(new { code = "INVALID_PASSAGE_ID", message = "검사 회차 번호는 양의 정수여야 합니다." });
        try
        {
            var passage = await service.GetPassageAsync(passageId, cancellationToken);
            if (passage is null)
                return NotFound(new { code = "PASSAGE_NOT_FOUND", message = "해당 검사 회차가 없습니다." });
            return Ok(passage);
        }
        catch (DatabaseAccessException error)
        {
            return StatusCode(503, new { code = "DATABASE_UNAVAILABLE", status = error.Status, message = error.Message });
        }
    }
}
