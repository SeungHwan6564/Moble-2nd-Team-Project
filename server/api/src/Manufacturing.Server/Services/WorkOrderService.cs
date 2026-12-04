// 생산 작업의 시작·종료 조건과 재전송 판단을 담당한다. MCU 운전 시작·정지 명령과는 별개다.
// Service가 잠금·트랜잭션을 열고 Repository로 SQL을 수행한 뒤 성공할 때만 커밋한다.
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using Manufacturing.Server.Data;
using Manufacturing.Server.DTOs;
using Manufacturing.Server.Repositories;
using MySqlConnector;

namespace Manufacturing.Server.Services;

public sealed class WorkOrderService(WorkOrderRepository repository, InspectionDatabase database,
    IConfiguration configuration, ILogger<WorkOrderService> logger)
{
    public Task<WorkOrderResponse?> GetAsync(int id, CancellationToken ct) => ExecuteAsync(() => repository.GetAsync(id, ct));
    public Task<WorkOrderResponse?> GetCurrentAsync(CancellationToken ct) => ExecuteAsync(async () =>
    {
        var rows = await repository.GetRunningAsync(ct);
        if (rows.Count > 1)
            throw new WorkOrderException(409, "MULTIPLE_RUNNING_WORK_ORDERS", "진행 중 작업이 여러 개입니다. 작업 번호를 임의 선택하지 말고 담당자에게 확인해 주세요.");
        return rows.SingleOrDefault();
    });

    public Task<WorkOrderMutationResponse> StartAsync(WorkOrderStartRequest request, CancellationToken ct)
    {
        CheckWrite();
        return ExecuteAsync(async () =>
        {
            string name = request.Name!.Trim();
            string? recipe = string.IsNullOrWhiteSpace(request.RecipeVersion) ? null : request.RecipeVersion.Trim();
            string hash = Convert.ToHexString(SHA256.HashData(Encoding.UTF8.GetBytes(JsonSerializer.Serialize(new { name, recipe })))).ToLowerInvariant();
            // 검사 저장과 같은 잠금을 잡는다. 다른 시작 요청이나 작업 종료가 판단 중간에 끼어들 수 없다.
            await using var unit = await InspectionWriteTransaction.OpenAsync(database, ct);
            var existing = await repository.FindStartRequestAsync(unit, request.RequestId!, ct);
            if (existing is not null)
            {
                if (existing.Value.PayloadHash != hash)
                    throw new WorkOrderException(409, "WORK_ORDER_REQUEST_CONFLICT", "같은 작업 시작 요청 ID에 다른 내용이 있습니다.");
                // 작업이 종료된 후 재전송돼도 기존 번호를 반환한다. 새 작업을 만들지 않는다.
                return new WorkOrderMutationResponse("ALREADY_STARTED", true, existing.Value.WorkOrder);
            }
            if ((await repository.GetRunningAsync(unit, ct)).Count > 0)
                throw new WorkOrderException(409, "WORK_ORDER_ALREADY_RUNNING", "이미 진행 중인 작업이 있습니다. 현재 작업을 확인해 주세요.");
            var now = DatabaseTime();
            int id = await repository.InsertAsync(unit, name, recipe, request.RequestId!, hash, now, ct);
            await unit.CommitAsync(ct);
            return new WorkOrderMutationResponse("STARTED", true, new(id, name, recipe, "RUNNING", Utc(now), null, Utc(now)));
        });
    }

    public Task<WorkOrderMutationResponse> FinishAsync(int id, CancellationToken ct)
    {
        CheckWrite();
        return ExecuteAsync(async () =>
        {
            await using var unit = await InspectionWriteTransaction.OpenAsync(database, ct);
            var current = await repository.FindForUpdateAsync(unit, id, ct)
                ?? throw new WorkOrderException(404, "WORK_ORDER_NOT_FOUND", "작업 번호가 없습니다.");
            // 종료 재요청은 최초 종료 시각을 유지한다. 상태 확인과 갱신도 같은 잠금 안에서 수행한다.
            if (current.Status == "COMPLETED") return new WorkOrderMutationResponse("ALREADY_FINISHED", true, current);
            if (current.Status != "RUNNING")
                throw new WorkOrderException(409, "WORK_ORDER_STATE_CONFLICT", "진행 중 작업만 종료할 수 있습니다.");
            var now = DatabaseTime();
            if (now < current.StartedAt.UtcDateTime)
                throw new WorkOrderException(409, "WORK_ORDER_TIME_CONFLICT", "서버 시각이 작업 시작 시각보다 빠릅니다. 시각 설정을 확인해 주세요.");
            await repository.FinishAsync(unit, id, now, ct);
            await unit.CommitAsync(ct);
            return new WorkOrderMutationResponse("FINISHED", true, current with { Status = "COMPLETED", EndedAt = Utc(now) });
        });
    }

    // 응답 시각과 MySQL DATETIME(6)의 정밀도를 맞춰 재조회 시 미세한 차이가 생기지 않게 한다.
    private static DateTime DatabaseTime()
    {
        var now = DateTime.UtcNow;
        return now.AddTicks(-(now.Ticks % 10));
    }
    private static DateTimeOffset Utc(DateTime value) => new(DateTime.SpecifyKind(value, DateTimeKind.Utc));

    private void CheckWrite()
    {
        if (!configuration.GetValue<bool>("InspectionStorage:Enabled"))
            throw new WorkOrderException(503, "STORAGE_DISABLED", "작업·검사 저장 기능이 비활성화되어 있습니다.");
    }

    private async Task<T> ExecuteAsync<T>(Func<Task<T>> action)
    {
        try
        {
            return await action();
        }
        catch (MySqlException error)
        {
            logger.LogWarning("작업 관리 MySQL 요청 실패. 오류 번호: {Number}", error.Number);
            throw new WorkOrderException(503, "WORK_ORDER_DATABASE_UNAVAILABLE", "DB 연결·작업 관리 권한·테이블을 확인해 주세요.");
        }
        catch (DatabaseAccessException error)
        {
            throw new WorkOrderException(503, error.Status, error.Message);
        }
        catch (SubmissionSaveException error)
        {
            throw new WorkOrderException(error.HttpStatus, error.Code, error.Message);
        }
        catch (Exception error) when (error is ArgumentException or FormatException or OverflowException)
        {
            throw new WorkOrderException(503, "WORK_ORDER_CONFIGURATION_INVALID", "작업 관리 DB 설정을 확인해 주세요.");
        }
    }
}
