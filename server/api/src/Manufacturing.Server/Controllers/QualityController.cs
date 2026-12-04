// 기존 검사 API와 분리한 품질 집계·알림 창구. GET은 알림을 생성하지 않는다.
using Manufacturing.Server.DTOs;
using Manufacturing.Server.Services;
using Microsoft.AspNetCore.Mvc;

namespace Manufacturing.Server.Controllers;

[ApiController]
[Route("api/v1/quality")]
[ResponseCache(NoStore = true, Location = ResponseCacheLocation.None)]
public sealed class QualityController(QualityService service) : ControllerBase
{
    [HttpGet("summary")]
    public Task<IActionResult> Summary(CancellationToken ct) => Handle(async () => Ok(await service.SummaryAsync(ct)));

    [HttpGet("alerts")]
    public Task<IActionResult> Alerts(CancellationToken ct, [FromQuery] string status = "active", [FromQuery] int limit = 50)
        => Handle(async () => Ok(await service.AlertsAsync(status, limit, ct)));

    [HttpPost("evaluations")]
    public Task<IActionResult> Evaluate(CancellationToken ct) => Handle(async () => Ok(await service.EvaluateAsync(ct)));

    [HttpPost("alerts/{alertId:int}/acknowledgements")]
    [RequestSizeLimit(8192)]
    public Task<IActionResult> Acknowledge(int alertId, [FromBody] QualityActionRequest request, CancellationToken ct)
        => Handle(async () => Ok(await service.ActionAsync(alertId, "ACKNOWLEDGE", request, ct)));

    [HttpPost("alerts/{alertId:int}/resolutions")]
    [RequestSizeLimit(8192)]
    public Task<IActionResult> Resolve(int alertId, [FromBody] QualityActionRequest request, CancellationToken ct)
        => Handle(async () => Ok(await service.ActionAsync(alertId, "RESOLVE", request, ct)));

    private async Task<IActionResult> Handle(Func<Task<IActionResult>> action)
    {
        try { return await action(); }
        catch (QualityException error)
        {
            return StatusCode(error.HttpStatus, new { code = error.Code, saved = false, message = error.Message });
        }
    }
}
