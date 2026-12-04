// 품질 현황 조회와 알림 발생·단계 상승·확인·해제의 업무 규칙을 담당한다. SQL은 Repository가 담당한다.
// 조회는 읽기만 하며 평가·조치만 DB를 변경한다. 모든 쓰기 판단은 공통 잠금·트랜잭션 안에서 수행한다.
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using Manufacturing.Server.Data;
using Manufacturing.Server.DTOs;
using Manufacturing.Server.Repositories;
using MySqlConnector;

namespace Manufacturing.Server.Services;

public sealed class QualityService(IConfiguration configuration, InspectionDatabase database,
    QualityRepository repository, QualityCalculator calculator, ILogger<QualityService> logger)
{
    public Task<QualitySummaryResponse> SummaryAsync(CancellationToken ct) => ExecuteAsync(async () =>
    {
        var policy = QualityPolicy.Read(configuration, false);
        var now = DateTimeOffset.UtcNow;
        return calculator.Calculate(await repository.SamplesAsync(policy, now, ct), policy, now);
    });

    public Task<QualityAlertsResponse> AlertsAsync(string status, int limit, CancellationToken ct) => ExecuteAsync(async () =>
    {
        QualityPolicy.Read(configuration, false);
        if (limit is < 1 or > 100 || status is not ("active" or "all" or "OPEN" or "ACKNOWLEDGED" or "RESOLVED"))
            throw new QualityException(400, "INVALID_QUALITY_FILTER", "status와 limit(1~100)을 확인해 주세요.");
        return new QualityAlertsResponse("DATABASE", DateTimeOffset.UtcNow, await repository.AlertsAsync(status, limit, ct));
    });

    public Task<QualityEvaluationResponse> EvaluateAsync(CancellationToken ct) => ExecuteAsync(async () =>
    {
        var policy = QualityPolicy.Read(configuration, true);
        await using var unit = await InspectionWriteTransaction.OpenAsync(database, ct);
        var now = DateTimeOffset.UtcNow;
        var samples = await repository.SamplesAsync(unit.Connection, unit.Transaction, policy, now, ct);
        var summary = calculator.Calculate(samples, policy, now);
        var counts = await ApplyAlertsAsync(unit, policy, summary, ct);
        await unit.CommitAsync(ct);
        return new QualityEvaluationResponse("EVALUATED", true, counts.Created, counts.Updated, summary);
    });

    public Task<QualityActionResponse> ActionAsync(int id, string action, QualityActionRequest request, CancellationToken ct) => ExecuteAsync(async () =>
    {
        QualityPolicy.Read(configuration, true);
        if (id <= 0) throw new QualityException(400, "INVALID_ALERT_ID", "알림 번호는 양의 정수입니다.");
        string actor = request.Actor!.Trim(), note = request.Note!.Trim();
        if (actor.Length == 0 || note.Length == 0)
            throw new QualityException(400, "INVALID_QUALITY_ACTION", "확인·조치의 작성자와 내용을 입력해 주세요.");
        string hash = Convert.ToHexString(SHA256.HashData(Encoding.UTF8.GetBytes(
            JsonSerializer.Serialize(new { id, action, actor, note })))).ToLowerInvariant();
        // 재전송 확인 → 상태 확인 → 상태 변경 → 조치 이력 기록을 같은 잠금·트랜잭션 안에서 처리한다.
        await using var unit = await InspectionWriteTransaction.OpenAsync(database, ct);
        var existing = await repository.FindActionAsync(unit, request.RequestId!, ct);
        if (existing is not null && (existing.AlertId != id || existing.PayloadHash != hash))
            throw new QualityException(409, "QUALITY_ACTION_CONFLICT", "같은 알림 조치 요청 ID에 다른 내용이 있습니다.");
        var current = await repository.GetAlertAsync(unit, id, ct);
        if (existing is not null) return new QualityActionResponse("ALREADY_APPLIED", true, current);
        if (action == "ACKNOWLEDGE" && current.Status == "RESOLVED")
            throw new QualityException(409, "QUALITY_ALERT_RESOLVED", "이미 해제된 알림입니다.");
        bool changed = action == "ACKNOWLEDGE" ? current.Status == "OPEN" : current.Status != "RESOLVED";
        if (changed)
            await repository.UpdateStatusAsync(unit, id, action == "ACKNOWLEDGE" ? "ACKNOWLEDGED" : "RESOLVED", DateTime.UtcNow, ct);
        // 이미 같은 상태여도 새 요청의 이력을 남긴다. 같은 UUID 재전송만 위에서 기록을 생략한다.
        await repository.InsertActionAsync(unit, id, action, actor, note, request.RequestId!, hash, DateTime.UtcNow, ct);
        var updated = await repository.GetAlertAsync(unit, id, ct);
        await unit.CommitAsync(ct);
        return new QualityActionResponse(changed ? action == "ACKNOWLEDGE" ? "ACKNOWLEDGED" : "RESOLVED" : "ALREADY_APPLIED", true, updated);
    });

    // 계산 결과를 DB 알림으로 적용하는 업무 규칙이다. SQL 자체는 Repository에 둔다.
    // 같은 평가의 모든 유형과 조치 요청은 공통 잠금 아래 처리하므로 판단과 갱신 사이에 상태가 바뀌지 않는다.
    private async Task<(int Created, int Updated)> ApplyAlertsAsync(InspectionWriteTransaction unit, QualityPolicy policy,
        QualitySummaryResponse summary, CancellationToken ct)
    {
        int created = 0, updated = 0;
        foreach (var item in summary.Items)
        {
            // 표본 부족·비율 하락으로 기존 점검 요청을 자동 해제하지 않는다.
            if (item.SampleStatus != "READY" || item.Severity is not ("WARNING" or "INSPECTION_REQUEST")) continue;
            string key = $"qv1:{policy.Fingerprint[..20]}:{item.DefectType}";
            var rule = await repository.FindRuleAsync(unit, key, ct);
            if (rule is not null && rule.PayloadHash != policy.Fingerprint)
                throw new QualityException(409, "QUALITY_RULE_CONFLICT", "같은 품질 규칙 코드에 다른 내용이 있습니다.");
            if (rule is not null && !rule.Enabled) continue;
            int ruleId = rule?.Id ?? await repository.InsertRuleAsync(unit, policy, item, key, ct);
            var previous = await repository.FindLatestAsync(unit, ruleId, ct);
            bool active = previous is not null && previous.Status is ("OPEN" or "ACKNOWLEDGED");
            if (!active && previous is not null &&
                item.LastValidPassageId.GetValueOrDefault() <= previous.Snapshot.Item.LastValidPassageId.GetValueOrDefault())
                continue; // 해제 직후 같은 검사 자료로 다시 발생시키지 않는다.

            bool upgrade = active && previous!.Severity == "WARNING" && item.Severity == "INSPECTION_REQUEST";
            // 상승한 알림은 확인 상태를 다시 OPEN으로 바꾼다. 비율이 내려가도 기존 점검 수준은 유지한다.
            string severity = item.Severity == "INSPECTION_REQUEST" || active && previous!.Severity == "INSPECTION_REQUEST"
                ? "INSPECTION_REQUEST" : "WARNING";
            decimal threshold = severity == "INSPECTION_REQUEST" ? policy.InspectionRequestPercent : policy.WarningPercent;
            string title = $"{DefectName(item.DefectType)}: {item.ProcessName} {(severity == "INSPECTION_REQUEST" ? "점검 요청" : "주의")}";
            string message = $"시험용 임시 정책: 최근 {policy.WindowMinutes}분, 유효 {item.ValidCount}제품 중 불량 {item.DefectCount}제품. 알림 확인·해제는 검사 이력과 비율을 초기화하지 않습니다.";
            string guide = $"{item.ProcessName}의 설비·자재·작업 상태를 확인해 주세요. 불량의 원인 공정이 확정됐다는 뜻은 아닙니다.";
            await repository.SaveAlertAsync(unit, new QualityAlertWrite(ruleId, key, active ? previous!.Id : null,
                upgrade, severity, threshold, title, message, guide, new(policy.PolicyStatus, item), summary.GeneratedAt), ct);
            if (active) updated++; else created++;
        }
        return (created, updated);
    }

    private static string DefectName(string value) => value switch
    { "MCP_PIN_MISSING" => "핀 누락률", "MCP_LABEL_MISSING" => "라벨 누락률", _ => "렌즈 누락률" };

    private async Task<T> ExecuteAsync<T>(Func<Task<T>> action)
    {
        try { return await action(); }
        catch (MySqlException error)
        {
            logger.LogWarning("품질 API MySQL 실패. 오류 번호: {Number}", error.Number);
            throw new QualityException(503, "QUALITY_DATABASE_UNAVAILABLE", "DB 연결·품질 테이블·계정 권한을 확인해 주세요.");
        }
        catch (DatabaseAccessException error) { throw new QualityException(503, error.Status, error.Message); }
        catch (SubmissionSaveException error) { throw new QualityException(error.HttpStatus, error.Code, error.Message); }
        catch (Exception error) when (error is ArgumentException or FormatException or OverflowException or InvalidOperationException or JsonException)
        {
            logger.LogWarning("품질 API 자료·설정 확인 필요. 유형: {Type}", error.GetType().Name);
            throw new QualityException(503, "QUALITY_CONFIGURATION_INVALID", "품질 설정·저장 자료를 확인해 주세요.");
        }
    }
}
