// 검사·알림·조치의 SQL과 DB 코드 변환을 담당한다. 발생·단계 상승·재전송·상태 전이 판단은 QualityService가 담당한다.
// Service가 연 트랜잭션을 받아 SQL을 수행하며 자체 커밋하지 않는다. DDL·계정 관리는 하지 않는다.
using System.Text.Json;
using Manufacturing.Server.Data;
using Manufacturing.Server.DTOs;
using Manufacturing.Server.Services;
using MySqlConnector;

namespace Manufacturing.Server.Repositories;

public sealed class QualityRepository(InspectionDatabase database)
{
    // 이미 저장된 rule_snapshot JSON과 동일한 이름·검증 규칙을 유지한다.
    private static readonly JsonSerializerOptions JsonOptions = new()
    {
        PropertyNamingPolicy = JsonNamingPolicy.SnakeCaseLower,
        UnmappedMemberHandling = System.Text.Json.Serialization.JsonUnmappedMemberHandling.Disallow,
        MaxDepth = 16
    };

    public async Task<IReadOnlyList<QualitySample>> SamplesAsync(QualityPolicy policy, DateTimeOffset now, CancellationToken ct)
    {
        await using var connection = await database.OpenAsync(ct);
        return await SamplesAsync(connection, null, policy, now, ct);
    }

    public async Task<IReadOnlyList<QualitySample>> SamplesAsync(MySqlConnection connection, MySqlTransaction? transaction,
        QualityPolicy policy, DateTimeOffset now, CancellationToken ct)
    {
        // 검사 시각(회차 created_at)의 [시작, 종료) 구간. SIMULATOR·DEMO는 감시 분모에서 제외한다.
        // 1만 제품을 넘으면 일부만 정상으로 계산하지 않고 명시적인 확인 불가를 반환한다.
        await using var command = Command(connection, transaction, """
            SELECT p.id,p.component_type,p.final_judgment,
                   r.id,r.position,r.judgment,r.source,d.defect_type,d.pin_number
            FROM (SELECT id,component_type,final_judgment FROM passages
                  WHERE created_at>=@start AND created_at<@end AND finalization_source='VISION_PC'
                    AND component_type IN ('MCP3008','RASPBERRY_PI_CAMERA_MODULE')
                  ORDER BY id LIMIT 10001) p
            LEFT JOIN inspection_results r ON r.passage_id=p.id
            LEFT JOIN defect_details d ON d.inspection_result_id=r.id
            ORDER BY p.id,r.id,d.id
            """, ("@start", now.AddMinutes(-policy.WindowMinutes).UtcDateTime), ("@end", now.UtcDateTime));
        await using var reader = await command.ExecuteReaderAsync(ct);
        var samples = new Dictionary<int, QualitySample>();
        var channels = new Dictionary<int, QualityChannel>();
        while (await reader.ReadAsync(ct))
        {
            int passageId = reader.GetInt32(0);
            if (!samples.TryGetValue(passageId, out var sample))
            {
                sample = new(passageId, reader.GetString(1), reader.IsDBNull(2) ? null : reader.GetString(2), []);
                samples.Add(passageId, sample);
                if (samples.Count > 10000)
                    throw new QualityException(503, "QUALITY_SAMPLE_LIMIT", "집계 구간이 1만 제품을 초과했습니다. 구간을 줄이거나 집계 구현을 확장해 주세요.");
            }
            if (reader.IsDBNull(3)) continue;
            int resultId = reader.GetInt32(3);
            if (!channels.TryGetValue(resultId, out var channel))
            {
                channel = new(resultId, reader.GetString(4), reader.GetString(5), reader.GetString(6), []);
                channels.Add(resultId, channel);
                sample.Channels.Add(channel);
            }
            if (!reader.IsDBNull(7)) channel.Defects.Add(new(reader.GetString(7), reader.IsDBNull(8) ? null : reader.GetInt32(8)));
        }
        return samples.Values.ToArray();
    }

    // 정책 코드에 해당하는 DB 행만 읽는다. 지문 충돌·비활성 처리는 Service가 판단한다.
    public async Task<QualityRuleRecord?> FindRuleAsync(InspectionWriteTransaction unit, string key, CancellationToken ct)
    {
        await using var command = Command(unit.Connection, unit.Transaction,
            "SELECT id,payload_hash,enabled FROM alert_rules WHERE code=@key", ("@key", key));
        await using var reader = await command.ExecuteReaderAsync(ct);
        return await reader.ReadAsync(ct) ? new(reader.GetInt32(0), reader.GetString(1), reader.GetBoolean(2)) : null;
    }

    public async Task<int> InsertRuleAsync(InspectionWriteTransaction unit, QualityPolicy policy,
        QualityItemResponse item, string key, CancellationToken ct)
    {
        // 이 기능 전용 규칙만 추가한다. 기존 담당자 규칙은 덮어쓰지 않는다.
        await using var insert = Command(unit.Connection, unit.Transaction, """
            INSERT INTO alert_rules(code,name,component_type,defect_type,window_minutes,minimum_count,
            threshold_percent,undecidable_policy,enabled,inspection_item,position,request_id,payload_hash)
            VALUES(@key,@name,@component,@type,@minutes,@minimum,@threshold,'exclude',1,NULL,NULL,@key,@hash)
            """, ("@key", key), ("@name", "임시 품질 감시: " + item.DefectType), ("@component", item.ComponentType),
            ("@type", item.DefectType), ("@minutes", policy.WindowMinutes), ("@minimum", policy.MinimumCount),
            ("@threshold", policy.WarningPercent), ("@hash", policy.Fingerprint));
        await insert.ExecuteNonQueryAsync(ct);
        return checked((int)insert.LastInsertedId);
    }

    public async Task<QualityAlertRecord?> FindLatestAsync(InspectionWriteTransaction unit, int ruleId, CancellationToken ct)
    {
        await using var command = Command(unit.Connection, unit.Transaction,
            "SELECT id,status,severity,rule_snapshot FROM alerts WHERE rule_id=@rule ORDER BY id DESC LIMIT 1 FOR UPDATE", ("@rule", ruleId));
        await using var reader = await command.ExecuteReaderAsync(ct);
        return await reader.ReadAsync(ct)
            ? new(reader.GetInt32(0), reader.GetString(1), ApiSeverity(reader.GetString(2)), Snapshot(reader.GetString(3))) : null;
    }

    // 알림을 만들지·갱신할지는 이미 Service가 결정했다. 여기서는 DB 코드 변환과 SQL 기록만 한다.
    public async Task SaveAlertAsync(InspectionWriteTransaction unit, QualityAlertWrite write, CancellationToken ct)
    {
        var item = write.Snapshot.Item;
        var values = new (string, object?)[]
        {
            ("@rule", write.RuleId), ("@key", write.RuleKey), ("@title", write.Title), ("@message", write.Message), ("@guide", write.Guide),
            ("@bad", item.DefectCount), ("@valid", item.ValidCount), ("@rate", item.DefectRatePercent),
            ("@threshold", write.Threshold), ("@severity", write.Severity == "INSPECTION_REQUEST" ? "INSPECTION" : write.Severity),
            ("@start", item.Window.Start.UtcDateTime), ("@end", item.Window.End.UtcDateTime), ("@now", write.Now.UtcDateTime),
            ("@snapshot", JsonSerializer.Serialize(write.Snapshot, JsonOptions)), ("@id", write.ExistingId), ("@upgrade", write.Upgrade)
        };
        string sql = write.ExistingId is not null ? """
            UPDATE alerts SET title=@title,message=@message,check_guide=@guide,
            defect_count=@bad,valid_count=@valid,defect_rate_percent=@rate,threshold_percent=@threshold,
            severity=@severity,window_start=@start,window_end=@end,rule_snapshot=@snapshot,
            status=IF(@upgrade,'OPEN',status),acknowledged_at=IF(@upgrade,NULL,acknowledged_at)
            WHERE id=@id
            """ : """
            INSERT INTO alerts(rule_id,title,message,check_guide,defect_count,valid_count,defect_rate_percent,
            threshold_percent,status,severity,window_start,window_end,occurred_at,source,active_rule_key,rule_snapshot)
            VALUES(@rule,@title,@message,@guide,@bad,@valid,@rate,@threshold,'OPEN',@severity,@start,@end,@now,'QUALITY_API',@key,@snapshot)
            """;
        await using var command = Command(unit.Connection, unit.Transaction, sql, values);
        await command.ExecuteNonQueryAsync(ct);
    }

    public async Task<IReadOnlyList<QualityAlertResponse>> AlertsAsync(string status, int limit, CancellationToken ct)
    {
        await using var connection = await database.OpenAsync(ct);
        string filter = status == "active" ? " AND a.status IN ('OPEN','ACKNOWLEDGED')"
            : status == "all" ? "" : " AND a.status=@status";
        await using var command = Command(connection, null, AlertSelect + filter + " ORDER BY a.occurred_at DESC,a.id DESC LIMIT @limit",
            ("@status", status), ("@limit", limit));
        await using var reader = await command.ExecuteReaderAsync(ct);
        var result = new List<QualityAlertResponse>();
        while (await reader.ReadAsync(ct)) result.Add(ReadAlert(reader));
        return result;
    }

    public async Task<QualityActionRecord?> FindActionAsync(InspectionWriteTransaction unit, string requestId, CancellationToken ct)
    {
        await using var command = Command(unit.Connection, unit.Transaction,
            "SELECT alert_id,payload_hash FROM alert_actions WHERE request_id=@request", ("@request", requestId));
        await using var reader = await command.ExecuteReaderAsync(ct);
        return await reader.ReadAsync(ct) ? new(reader.GetInt32(0), reader.GetString(1)) : null;
    }

    public async Task UpdateStatusAsync(InspectionWriteTransaction unit, int id, string status, DateTime now, CancellationToken ct)
    {
        // Service가 결정한 상태만 기록한다. SQL에 넣는 열 이름은 고정하고 요청 문자열을 연결하지 않는다.
        string sql = status == "ACKNOWLEDGED"
            ? "UPDATE alerts SET status='ACKNOWLEDGED',acknowledged_at=@now WHERE id=@id"
            : "UPDATE alerts SET status='RESOLVED',resolved_at=@now,active_rule_key=NULL WHERE id=@id";
        await using var command = Command(unit.Connection, unit.Transaction, sql, ("@id", id), ("@now", now));
        await command.ExecuteNonQueryAsync(ct);
    }

    public async Task InsertActionAsync(InspectionWriteTransaction unit, int id, string action, string actor,
        string note, string requestId, string hash, DateTime now, CancellationToken ct)
    {
        await using var command = Command(unit.Connection, unit.Transaction, """
            INSERT INTO alert_actions(alert_id,action_type,actor,note,created_at,request_id,payload_hash)
            VALUES(@id,@action,@actor,@note,@now,@request,@hash)
            """, ("@id", id), ("@action", action), ("@actor", actor), ("@note", note),
            ("@now", now), ("@request", requestId), ("@hash", hash));
        await command.ExecuteNonQueryAsync(ct);
    }

    public async Task<QualityAlertResponse> GetAlertAsync(InspectionWriteTransaction unit, int id, CancellationToken ct)
    {
        await using var command = Command(unit.Connection, unit.Transaction, AlertSelect + " AND a.id=@id FOR UPDATE", ("@id", id));
        await using var reader = await command.ExecuteReaderAsync(ct);
        if (!await reader.ReadAsync(ct)) throw new QualityException(404, "QUALITY_ALERT_NOT_FOUND", "해당 품질 알림이 없습니다.");
        return ReadAlert(reader);
    }

    private const string AlertSelect = """
        SELECT a.id,a.title,a.message,a.check_guide,a.valid_count,a.defect_count,a.defect_rate_percent,
               a.threshold_percent,a.status,a.severity,a.occurred_at,a.acknowledged_at,a.resolved_at,a.rule_snapshot
        FROM alerts a JOIN alert_rules r ON r.id=a.rule_id
        WHERE r.code LIKE 'qv1:%' AND a.source='QUALITY_API'
        """;

    private static QualityAlertResponse ReadAlert(MySqlDataReader r)
    {
        var snapshot = Snapshot(r.GetString(13));
        return new(r.GetInt32(0), snapshot.Item.ComponentType, snapshot.Item.DefectType,
            ApiSeverity(r.GetString(9)), r.GetString(8),
            r.GetString(1), r.GetString(2), snapshot.Item.ProcessName, r.GetString(3),
            r.GetInt32(4), r.GetInt32(5), r.GetDecimal(6), r.GetDecimal(7), Utc(r.GetDateTime(10)),
            r.IsDBNull(11) ? null : Utc(r.GetDateTime(11)), r.IsDBNull(12) ? null : Utc(r.GetDateTime(12)),
            snapshot.Item.Window, snapshot.PolicyStatus);
    }

    private static QualityAlertSnapshot Snapshot(string json)
    {
        var snapshot = JsonSerializer.Deserialize<QualityAlertSnapshot>(json, JsonOptions);
        if (snapshot?.Item?.Window is null || string.IsNullOrWhiteSpace(snapshot.PolicyStatus))
            throw new QualityException(503, "QUALITY_SNAPSHOT_INVALID", "알림의 집계 근거를 확인해 주세요.");
        return snapshot;
    }
    private static DateTimeOffset Utc(DateTime value) => new(DateTime.SpecifyKind(value, DateTimeKind.Utc));
    // DB VARCHAR(16)의 INSPECTION을 외부 공통 코드로 변환한다.
    private static string ApiSeverity(string value) => value == "INSPECTION" ? "INSPECTION_REQUEST" : value;
    private static MySqlCommand Command(MySqlConnection connection, MySqlTransaction? transaction, string sql,
        params (string Name, object? Value)[] values)
    {
        var command = new MySqlCommand(sql, connection, transaction);
        foreach (var (name, value) in values) command.Parameters.AddWithValue(name, value ?? DBNull.Value);
        return command;
    }
}
