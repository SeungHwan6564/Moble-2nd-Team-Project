// 날짜·품종·출처로 조회한 같은 읽기 시점의 제품과 상세를 한 번에 묶는다.
using System.Data;
using System.Text.RegularExpressions;
using Manufacturing.Server.Data;
using Manufacturing.Server.DTOs;
using Manufacturing.Server.Services;
using MySqlConnector;

namespace Manufacturing.Server.Repositories;

public sealed class PassageHistoryRepository(InspectionDatabase database)
{
    public async Task<HistoryRead> ReadAsync(PassageHistoryFilter filter, CancellationToken ct, bool supportedOnly = false)
    {
        await using var connection = await database.OpenAsync(ct);
        // 최대 ID와 내용을 같은 읽기 트랜잭션에서 읽어 요청 내부의 조회 시점을 맞춘다.
        await using var transaction = await connection.BeginTransactionAsync(IsolationLevel.RepeatableRead, ct);
        int maximum;
        await using (var max = new MySqlCommand("SELECT COALESCE(MAX(id),0) FROM passages", connection, transaction))
            maximum = Convert.ToInt32(await max.ExecuteScalarAsync(ct));
        if (filter.Snapshot > maximum)
            throw new HistoryException(400, "INVALID_HISTORY_FILTER", "목록 ID 상한이 현재 회차 범위를 초과했습니다.");
        int bound = filter.Snapshot ?? maximum;
        const string sql = """
            SELECT p.id,p.work_order_id,p.component_type,p.final_judgment,p.created_at,p.finalization_source,p.request_id,
                   r.id,r.position,r.inspection_item,r.judgment,r.criteria_version,r.image_path,r.inspected_at,
                   d.id,d.defect_type,d.location,d.pin_number,r.source
            FROM (SELECT * FROM passages WHERE id<=@bound AND created_at>=@start AND created_at<@end
                  AND (@component IS NULL OR component_type=@component)
                  AND (@supportedOnly=0 OR component_type IN ('MCP3008','RASPBERRY_PI_CAMERA_MODULE','UNKNOWN'))
                  AND (@source='all' OR BINARY finalization_source=BINARY @source)
                  AND (@id IS NULL OR id=@id) ORDER BY id DESC LIMIT 10001) p
            LEFT JOIN inspection_results r ON r.passage_id=p.id
            LEFT JOIN defect_details d ON d.inspection_result_id=r.id
            ORDER BY p.id DESC,r.id,d.id
            """;
        await using var command = new MySqlCommand(sql, connection, transaction);
        command.Parameters.AddWithValue("@bound", bound);
        command.Parameters.AddWithValue("@supportedOnly", supportedOnly);
        command.Parameters.AddWithValue("@start", filter.StartUtc);
        command.Parameters.AddWithValue("@end", filter.EndUtc);
        command.Parameters.AddWithValue("@component", (object?)(filter.Component == "CAMERA_MODULE" ? "RASPBERRY_PI_CAMERA_MODULE" : filter.Component) ?? DBNull.Value);
        command.Parameters.AddWithValue("@source", filter.Source);
        command.Parameters.AddWithValue("@id", (object?)filter.PassageId ?? DBNull.Value);
        var passages = new Dictionary<int, HistoryPassage>();
        var results = new Dictionary<int, InspectionResultResponse>();
        await using (var reader = await command.ExecuteReaderAsync(ct))
        {
            while (await reader.ReadAsync(ct))
            {
                int id = reader.GetInt32(0);
                if (!passages.TryGetValue(id, out var item))
                {
                    var passage = new PassageResponse
                    {
                        PassageId = id, WorkOrderId = reader.GetInt32(1), ComponentType = reader.GetString(2),
                        FinalJudgment = reader.IsDBNull(3) ? null : reader.GetString(3), CreatedAt = Utc(reader.GetDateTime(4))
                    };
                    string? source = reader.IsDBNull(5) ? null : reader.GetString(5);
                    string requestId = reader.GetString(6);
                    item = new(passage, source, source == "VISION_PC" && Regex.IsMatch(requestId, "^[0-9a-f]{32}$") ? requestId : null);
                    passages.Add(id, item);
                    if (passages.Count > 10000)
                        throw new HistoryException(503, "HISTORY_RESULT_LIMIT", "검색 후보가 1만 제품을 초과했습니다. 날짜·품종 조건을 좁혀 주세요.");
                }
                if (reader.IsDBNull(7)) continue;
                int resultId = reader.GetInt32(7);
                if (!results.TryGetValue(resultId, out var result))
                {
                    result = new InspectionResultResponse
                    {
                        ResultId = resultId, Position = reader.GetString(8), InspectionItem = reader.GetString(9),
                        Judgment = reader.GetString(10), CriteriaVersion = reader.GetString(11),
                        Source = reader.IsDBNull(18) ? null : reader.GetString(18),
                        ImagePath = reader.IsDBNull(12) ? null : reader.GetString(12), InspectedAt = Utc(reader.GetDateTime(13))
                    };
                    results.Add(resultId, result);
                    item.Passage.Results.Add(result);
                }
                if (!reader.IsDBNull(14)) result.Defects.Add(new DefectResponse
                {
                    DefectId = reader.GetInt32(14), DefectType = reader.GetString(15),
                    Location = reader.IsDBNull(16) ? null : reader.GetString(16), PinNumber = reader.IsDBNull(17) ? null : reader.GetInt32(17)
                });
            }
        }
        await transaction.CommitAsync(ct);
        return new(bound, passages.Values.ToArray());
    }
    private static DateTimeOffset Utc(DateTime value) => new(DateTime.SpecifyKind(value, DateTimeKind.Utc));
}
