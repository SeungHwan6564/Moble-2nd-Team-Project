// 제품 한 개의 TOP·LEFT·RIGHT 통합 결과를 검증하거나 UUID만 발급한다. DB에 회차를 생성하지 않는다.
using Manufacturing.Server.DTOs;
using Manufacturing.Server.Services;
using Microsoft.AspNetCore.Mvc;

namespace Manufacturing.Server.Controllers;

[ApiController]
[Route("api/v1/inspection-bundles")]
public sealed class InspectionBundlesController(InspectionBundleService service) : ControllerBase
{
    // 자동 ID만 생성한다. DB 회차 생성이나 제품 투입·촬영 명령은 아니다.
    [HttpPost("identity")]
    public IActionResult CreateIdentity() => Ok(new
    {
        inspection_id = Guid.NewGuid().ToString("N"),
        request_id = Guid.NewGuid().ToString("N"),
        schema_version = 2,
        saved = false,
        message = "ID만 생성했습니다. PC에 보관하고 같은 검사 결과 재전송에 재사용해 주세요."
    });
    [HttpPost("validate")]
    [RequestSizeLimit(32 * 1024)]
    public IActionResult Validate([FromBody] InspectionBundleRequest request)
    {
        var errors = service.Validate(request);
        if (errors.Count > 0)
            return BadRequest(new { code = "INVALID_REQUEST", saved = false, message = "통합 검사 결과의 관계를 확인해 주세요.", errors = new { bundle = errors } });
        return Ok(new
        {
            code = "BUNDLE_VALIDATED_ONLY",
            validated = true,
            saved = false,
            inspection_id = request.InspectionId,
            request_id = request.RequestId,
            schema_version = request.SchemaVersion,
            policy_version = "bundle-draft-v2",
            execution_status = service.GetExecutionStatus(request),
            final_judgment = service.GetFinalJudgment(request),
            process_context = request.ProcessContext,
            defect_codes = request.Cameras!.SelectMany(camera => camera!.Defects!).Select(defect => defect!.DefectType).Distinct().OrderBy(code => code).ToArray(),
            message = "통합 형식 검증 결과입니다. 실제 검사·DB 저장·중복 방지·분류 제어는 수행하지 않았습니다."
        });
    }
}
