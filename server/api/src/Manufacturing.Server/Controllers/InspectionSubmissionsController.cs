// 검사 PC가 보낸 multipart(metadata JSON + 채널별 PNG)를 받는 API다.
// validate는 검증만 하고, 경로 접미사 없는 POST는 같은 검증을 거친 뒤 실제 저장을 요청한다.
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using Manufacturing.Server.DTOs;
using Manufacturing.Server.Services;
using Microsoft.AspNetCore.Mvc;

namespace Manufacturing.Server.Controllers;

[ApiController]
[Route("api/v1/inspection-submissions")]
public sealed class InspectionSubmissionsController(InspectionSubmissionService service, InspectionBundleService bundles, InspectionSubmissionSaveService saver) : ControllerBase
{
    [HttpPost("validate")]
    [Consumes("multipart/form-data")]
    [RequestSizeLimit(InspectionSubmissionService.MaxRequestBytes)]
    [RequestFormLimits(MultipartBodyLengthLimit = InspectionSubmissionService.MaxRequestBytes, ValueLengthLimit = InspectionSubmissionService.MaxMetadataBytes)]
    public Task<IActionResult> Validate(CancellationToken cancellationToken) => ReceiveAsync(false, cancellationToken);
    [HttpPost]
    [Consumes("multipart/form-data")]
    [RequestSizeLimit(InspectionSubmissionService.MaxRequestBytes)]
    [RequestFormLimits(MultipartBodyLengthLimit = InspectionSubmissionService.MaxRequestBytes, ValueLengthLimit = InspectionSubmissionService.MaxMetadataBytes)]
    public Task<IActionResult> Save(CancellationToken cancellationToken) => ReceiveAsync(true, cancellationToken);
    private async Task<IActionResult> ReceiveAsync(bool save, CancellationToken cancellationToken)
    {
        try
        {
            var form = await Request.ReadFormAsync(cancellationToken);
            if (form.Keys.Count() != 1 || !form.ContainsKey("metadata") || form["metadata"].Count != 1)
                return Invalid("metadata 텍스트 필드 한 개와 채널별 이미지 파일만 보내 주세요.");
            string metadata = form["metadata"][0]!;
            if (Encoding.UTF8.GetByteCount(metadata) > InspectionSubmissionService.MaxMetadataBytes)
                return Invalid("metadata는 UTF-8 32KiB 이내입니다.");
            var request = JsonSerializer.Deserialize<InspectionSubmissionRequest>(metadata, InspectionSubmissionService.JsonOptions);
            if (request is null)
                return Invalid("metadata JSON 객체가 필요합니다.");
            // metadata는 문자열에서 직접 역직렬화했으므로 중첩 DTO의 필수값·관계 규칙을 여기서 검사한다.
            var errors = service.ValidateMetadata(request);
            if (errors.Count != 0)
                return Invalid(errors.ToArray());
            // 검사 대상 채널만 파일이 필요하다. NOT_REQUIRED는 JSON에는 포함하되 파일을 보내지 않는다.
            var requiredRoles = request.Bundle!.Cameras!.Where(c => c!.Status != "NOT_REQUIRED").Select(c => c!.Position!).ToHashSet(StringComparer.Ordinal);
            var hashes = new Dictionary<string, string>(StringComparer.Ordinal);
            var images = new Dictionary<string, byte[]>(StringComparer.Ordinal);
            foreach (var file in form.Files)
            {
                string? role = file.Name switch
                {
                    "top_image" => "TOP",
                    "left_image" => "LEFT",
                    "right_image" => "RIGHT",
                    _ => null
                };
                if (role is null || !requiredRoles.Contains(role) || hashes.ContainsKey(role))
                    return Invalid("이미지 필드가 중복·미지원이거나 검사 비대상입니다.");
                if (file.Length is <= 0 or > InspectionSubmissionService.MaxImageBytes)
                    return Invalid("이미지는 채널별 0바이트 초과·5MiB 이하입니다.");
                await using var stream = new MemoryStream();
                await file.CopyToAsync(stream, cancellationToken);
                byte[] bytes = stream.ToArray();
                if (!InspectionSubmissionService.IsPng(bytes))
                    return Invalid("유효한 PNG 구조의 검출 이미지를 보내 주세요.");
                images.Add(role, bytes);
                hashes.Add(role, Convert.ToHexString(SHA256.HashData(bytes)).ToLowerInvariant());
            }

            if (!requiredRoles.SetEquals(hashes.Keys))
                return Invalid("검사를 수행한 모든 채널의 PNG 이미지가 필요합니다.");
            // 이미지 바이트까지 포함한 지문으로 같은 ID에 다른 내용이 오는지 판별한다.
            string hash = service.Fingerprint(request, hashes);
            if (save)
            {
                var result = await saver.SaveAsync(new ValidatedSubmission(request, images, hashes, hash, bundles.GetFinalJudgment(request.Bundle)!), cancellationToken);
                return StatusCode(result.Code == "SAVED" ? 201 : 200, result);
            }

            return Ok(new
            {
                code = "SUBMISSION_VALIDATED_ONLY",
                validated = true,
                saved = false,
                request.Bundle.InspectionId,
                request.Bundle.RequestId,
                request.ContractVersion,
                request.WorkOrderId,
                execution_status = bundles.GetExecutionStatus(request.Bundle),
                final_judgment = bundles.GetFinalJudgment(request.Bundle),
                payload_hash = hash,
                image_roles = hashes.Keys.OrderBy(x => x).ToArray(),
                database_checked = false,
                message = "전송 형식·이미지 구조 검증만 완료했습니다. 작업 번호의 DB 존재 확인·저장은 수행하지 않았습니다."
            });
        }
        catch (SubmissionSaveException error)
        {
            return StatusCode(error.HttpStatus, new { code = error.Code, saved = false, message = error.Message });
        }
        catch (JsonException)
        {
            return Invalid("metadata JSON의 필드 이름·형식·자료형을 확인해 주세요.");
        }
        catch (InvalidDataException)
        {
            return Invalid("multipart 요청 형식 또는 필드 크기를 확인해 주세요.");
        }
    }

    private BadRequestObjectResult Invalid(params string[] errors) => BadRequest(new { code = "INVALID_SUBMISSION", validated = false, saved = false, message = "검사 전송 규칙을 확인해 주세요.", errors });
}
