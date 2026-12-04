using Manufacturing.Server.Services;
using Microsoft.AspNetCore.Mvc;

namespace Manufacturing.Server.Controllers;

[ApiController]
[Route("api/v1/statistics/inspections")]
[ResponseCache(NoStore = true, Location = ResponseCacheLocation.None)]
public sealed class PeriodStatisticsController(PeriodStatisticsService service) : ControllerBase
{
    // 업무 통계 조회만 수행한다. 품질 정책 활성화·최소100개·알림 생성과 독립적이다.
    [HttpGet]
    public async Task<IActionResult> Get(CancellationToken ct)
    {
        try { return Ok(await service.ReadAsync(PeriodStatisticsFilter.Parse(Request.Query), ct)); }
        catch (HistoryException e) { return StatusCode(e.HttpStatus, new { code = e.Code, saved = false, message = e.Message }); }
    }
}
