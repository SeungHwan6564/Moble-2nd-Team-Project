using Manufacturing.Server.Services;
using Microsoft.AspNetCore.Mvc;

namespace Manufacturing.Server.Controllers;

[ApiController]
[Route("api/v1/passages")]
[ResponseCache(NoStore = true, Location = ResponseCacheLocation.None)]
public sealed class PassageHistoryController(PassageHistoryService service) : ControllerBase
{
    [HttpGet]
    public async Task<IActionResult> List(CancellationToken ct)
    {
        try { return Ok(await service.ListAsync(PassageHistoryFilter.Parse(Request.Query, false), false, ct)); }
        catch (HistoryException error) { return Failure(error); }
    }
    [HttpGet("export.csv")]
    public async Task<IActionResult> Export(CancellationToken ct)
    {
        try
        {
            var filter = PassageHistoryFilter.Parse(Request.Query, true);
            var result = await service.ListAsync(filter, true, ct);
            // 같은 날짜의 기간 형식도 from_to를 포함한다. 기존 date 형식의 파일명은 그대로 둔다.
            string dates = filter.IsPeriodCsv ? $"{result.FromDate}_{result.ToDate}" : result.FromDate;
            return File(PassageHistoryService.Csv(result, filter.IsPeriodCsv, ct), "text/csv; charset=utf-8",
                $"inspection_history_{dates}_{filter.Source}.csv");
        }
        catch (HistoryException error) { return Failure(error); }
    }
    private ObjectResult Failure(HistoryException error) => StatusCode(error.HttpStatus,
        new { code = error.Code, saved = false, message = error.Message });
}
