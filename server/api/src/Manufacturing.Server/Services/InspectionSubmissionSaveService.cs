// 실제 저장 순서를 조율한다: 저장 설정 확인 → 중복 확인 → 작업 상태 확인 → 이미지 보관 → SQL 추가·커밋.
// 재검사 없이 같은 원본을 재전송할 수 있도록 ID·내용 지문을 비교한다.
using Manufacturing.Server.Data;
using Manufacturing.Server.DTOs;
using Manufacturing.Server.Repositories;
using MySqlConnector;

namespace Manufacturing.Server.Services;

public sealed class InspectionSubmissionSaveService(
    IConfiguration configuration,
    IInspectionSubmissionRepository repository,
    InspectionImageStorageService images,
    ILogger<InspectionSubmissionSaveService> logger
)
{
    public async Task<SubmissionSaveResponse> SaveAsync(ValidatedSubmission submission, CancellationToken cancellationToken)
    {
        if (!configuration.GetValue<bool>("InspectionStorage:Enabled"))
            throw new SubmissionSaveException(503, "STORAGE_DISABLED", "검사 저장 기능이 비활성화되어 있습니다. 전송 자료를 보관해 주세요.");
        images.CheckConfiguration();
        try
        {
            await using var session = await repository.OpenAsync(cancellationToken);
            var bundle = submission.Metadata.Bundle!;
            // 이미 저장된 요청부터 확인한다. 이후 작업이 종료됐어도 동일 결과의 성공 응답은 다시 줄 수 있다.
            var existing = await session.FindAsync(bundle.InspectionId!, bundle.RequestId!, cancellationToken);
            if (existing.Count > 0)
            {
                if (existing.Count != 1 || existing[0].InspectionId != bundle.InspectionId || existing[0].RequestId != bundle.RequestId || existing[0].PayloadHash != submission.PayloadHash)
                    throw new SubmissionSaveException(409, "SUBMISSION_CONFLICT", "같은 검사 ID 또는 요청 ID에 다른 결과가 있습니다. ID와 원본 요청을 확인해 주세요.");
                // 성공 DB 기록이 있어도 파일을 확인한다. 응답 유실·이전 중단 시 동일 자료로 복구 가능하다.
                await images.EnsureAsync(submission, cancellationToken);
                // 정책이 바뀌어도 같은 요청의 재전송에는 DB에 실제 저장된 판정을 돌려준다.
                return new("ALREADY_SAVED", true, bundle.InspectionId!, bundle.RequestId!, existing[0].PassageId, existing[0].FinalJudgment);
            }

            if (!await session.IsWorkOrderRunningAsync(submission.Metadata.WorkOrderId!.Value, cancellationToken))
                throw new SubmissionSaveException(422, "WORK_ORDER_NOT_RUNNING", "존재하는 RUNNING 작업 번호가 필요합니다. 전송 자료를 보관하고 작업 상태를 확인해 주세요.");
            // 이미지를 먼저 보관한 뒤 DB를 확정한다. DB 실패 시 파일은 남겨 같은 요청의 재시도에 재사용한다.
            var paths = await images.EnsureAsync(submission, cancellationToken);
            int passageId = await session.InsertAsync(submission, paths, cancellationToken);
            await session.CommitAsync(cancellationToken);
            return new("SAVED", true, bundle.InspectionId!, bundle.RequestId!, passageId, submission.FinalJudgment);
        }
        catch (MySqlException error)
        {
            logger.LogWarning("검사 저장 MySQL 실패. 오류 번호: {Number}", error.Number);
            throw new SubmissionSaveException(503, "DATABASE_WRITE_UNAVAILABLE", "DB 연결·저장 권한·스키마를 확인해 주세요. 같은 요청을 유지하고 재전송해 주세요.");
        }
        catch (DatabaseAccessException)
        {
            throw new SubmissionSaveException(503, "DATABASE_WRITE_UNAVAILABLE", "DB 접속 설정을 확인해 주세요. 같은 요청을 보관해 주세요.");
        }
        catch (Exception error) when (error is IOException or UnauthorizedAccessException)
        {
            logger.LogWarning("검사 이미지 보관 실패. 유형: {Type}", error.GetType().Name);
            throw new SubmissionSaveException(503, "IMAGE_STORAGE_UNAVAILABLE", "이미지 보관에 실패했습니다. 같은 요청을 보관하고 재전송해 주세요.");
        }
        catch (Exception error) when (error is ArgumentException or FormatException or OverflowException)
        {
            throw new SubmissionSaveException(503, "STORAGE_CONFIGURATION_INVALID", "저장 설정·자료형을 확인해 주세요. 같은 요청을 보관해 주세요.");
        }
    }
}
