// 생산 작업 생성·시작·조회·종료 API다. 입력과 HTTP 응답을 담당하고 작업 규칙은 Service에 맡긴다.
// 작업 시작 API는 벨트·카메라를 직접 작동시키는 운전 명령이 아니다.
using Manufacturing.Server.DTOs;
using Manufacturing.Server.Services;
using Microsoft.AspNetCore.Mvc;

namespace Manufacturing.Server.Controllers;

[ApiController]
[Route("api/v1/work-orders")]
public sealed class WorkOrdersController(WorkOrderService service) : ControllerBase
{
    // 기존 스키마에는 DRAFT가 없으므로 생성과 시작을 하나의 요청으로 처리한다.
    [HttpPost("start")]
    [RequestSizeLimit(8192)]
    public Task<IActionResult> Start([FromBody] WorkOrderStartRequest request, CancellationToken ct) => Handle(async () =>
    {
        var result = await service.StartAsync(request, ct);
        return StatusCode(result.Code == "STARTED" ? 201 : 200, result);
    });
    [HttpGet("current")]
    public Task<IActionResult> Current(CancellationToken ct) => Handle(async () =>
    {
        var result = await service.GetCurrentAsync(ct);
        return result is null ? NotFound(new { code = "NO_RUNNING_WORK_ORDER", message = "진행 중 작업이 없습니다." }) : Ok(result);
    });
    [HttpGet("{workOrderId:int}")]
    public Task<IActionResult> Get(int workOrderId, CancellationToken ct) => Handle(async () =>
    {
        if (workOrderId <= 0)
            return InvalidId();
        var result = await service.GetAsync(workOrderId, ct);
        return result is null ? NotFound(new { code = "WORK_ORDER_NOT_FOUND", message = "작업 번호가 없습니다." }) : Ok(result);
    });
    [HttpPost("{workOrderId:int}/finish")]
    public Task<IActionResult> Finish(int workOrderId, CancellationToken ct) => Handle(async () =>
    {
        if (workOrderId <= 0)
            return InvalidId();
        return Ok(await service.FinishAsync(workOrderId, ct));
    });
    private BadRequestObjectResult InvalidId() => BadRequest(new { code = "INVALID_WORK_ORDER_ID", saved = false, message = "작업 번호는 양의 정수입니다." });
    private async Task<IActionResult> Handle(Func<Task<IActionResult>> action)
    {
        try
        {
            return await action();
        }
        catch (WorkOrderException error)
        {
            return StatusCode(error.HttpStatus, new { code = error.Code, saved = false, message = error.Message });
        }
    }
}
