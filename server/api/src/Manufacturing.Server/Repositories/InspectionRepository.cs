// 검사 조회 전용 SQL을 실행하고 DB 행을 DTO로 묶는다. HTTP 응답이나 화면 표시는 담당하지 않는다.
using Manufacturing.Server.Data;
using Manufacturing.Server.DTOs;
using MySqlConnector;

namespace Manufacturing.Server.Repositories;

public sealed class InspectionRepository(InspectionDatabase database)
{
    public async Task CheckConnectionAsync(CancellationToken cancellationToken)
    {
        await using var connection = await database.OpenAsync(cancellationToken);
        await using var command = new MySqlCommand("SELECT 1", connection);
        await command.ExecuteScalarAsync(cancellationToken);
    }

    public async Task<PassageResponse?> GetPassageAsync(int passageId, CancellationToken cancellationToken)
    {
        await using var connection = await database.OpenAsync(cancellationToken);
        // 한 SQL로 회차·검사·불량 상세를 읽어 서로 다른 조회 시점의 혼입을 피한다.
        const string sql = """
            SELECT p.id, p.work_order_id, p.component_type, p.final_judgment, p.created_at,
                   r.id AS result_id, r.position, r.inspection_item, r.judgment,
                   r.criteria_version, r.image_path, r.inspected_at,
                   d.id AS defect_id, d.defect_type, d.location, d.pin_number,
                   p.finalization_source,p.request_id
            FROM passages AS p
            LEFT JOIN inspection_results AS r ON r.passage_id = p.id
            LEFT JOIN defect_details AS d ON d.inspection_result_id = r.id
            WHERE p.id = @passage_id
            ORDER BY r.id, d.id
            """;
        await using var command = new MySqlCommand(sql, connection);
        command.Parameters.AddWithValue("@passage_id", passageId);
        return (await ReadPassagesAsync(command, cancellationToken)).SingleOrDefault();
    }

    // 먼저 실제 검사 회차 최대50건을 고른 뒤 상세를 JOIN한다. 핀·카메라 개수로 LIMIT하지 않는다.
    // 상세/목록이 같은 변환 근거를 사용하며, 회차마다 DB를 재조회하는 N+1 요청은 만들지 않는다.
    public async Task<IReadOnlyList<PassageResponse>> GetRecentPassagesAsync(int limit, CancellationToken cancellationToken)
    {
        await using var connection = await database.OpenAsync(cancellationToken);
        const string sql = """
            SELECT p.id, p.work_order_id, p.component_type, p.final_judgment, p.created_at,
                   r.id AS result_id, r.position, r.inspection_item, r.judgment,
                   r.criteria_version, r.image_path, r.inspected_at,
                   d.id AS defect_id, d.defect_type, d.location, d.pin_number,
                   p.finalization_source,p.request_id
            FROM (SELECT * FROM passages
                  WHERE BINARY finalization_source=BINARY 'VISION_PC'
                    AND BINARY component_type IN ('MCP3008','RASPBERRY_PI_CAMERA_MODULE','UNKNOWN')
                  ORDER BY id DESC LIMIT @limit) p
            LEFT JOIN inspection_results AS r ON r.passage_id=p.id
            LEFT JOIN defect_details AS d ON d.inspection_result_id=r.id
            ORDER BY p.id DESC,r.id,d.id
            """;
        await using var command = new MySqlCommand(sql, connection);
        command.Parameters.AddWithValue("@limit", limit);
        return await ReadPassagesAsync(command, cancellationToken);
    }

    // 단건·목록 SQL의 열 순서를 맞추고 같은 회차·채널을 중복 없이 복원한다.
    private static async Task<IReadOnlyList<PassageResponse>> ReadPassagesAsync(MySqlCommand command, CancellationToken cancellationToken)
    {
        await using var reader = await command.ExecuteReaderAsync(cancellationToken);
        var passages = new Dictionary<int, PassageResponse>();
        // JOIN에서 같은 채널이 불량 상세 수만큼 반복되므로 결과 ID로 묶어 채널 중복 생성을 막는다.
        var results = new Dictionary<int, InspectionResultResponse>();
        while (await reader.ReadAsync(cancellationToken))
        {
            int passageId = reader.GetInt32(0);
            if (!passages.TryGetValue(passageId, out var passage))
            {
                passage = new PassageResponse
                {
                    PassageId = reader.GetInt32(0),
                    WorkOrderId = reader.GetInt32(1),
                    ComponentType = reader.GetString(2),
                    FinalJudgment = reader.IsDBNull(3) ? null : reader.GetString(3),
                    CreatedAt = AsUtc(reader.GetDateTime(4)),
                    Source = reader.IsDBNull(16) ? null : reader.GetString(16),
                    ProductInspectionId = !reader.IsDBNull(16) && reader.GetString(16) == "VISION_PC" &&
                        System.Text.RegularExpressions.Regex.IsMatch(reader.GetString(17), "^[0-9a-f]{32}$") ? reader.GetString(17) : null
                };
                passages.Add(passageId, passage);
            }
            if (reader.IsDBNull(5))
                continue;
            int resultId = reader.GetInt32(5);
            if (!results.TryGetValue(resultId, out var result))
            {
                result = new InspectionResultResponse
                {
                    ResultId = resultId,
                    Position = reader.GetString(6),
                    InspectionItem = reader.GetString(7),
                    Judgment = reader.GetString(8),
                    CriteriaVersion = reader.GetString(9),
                    ImagePath = reader.IsDBNull(10) ? null : reader.GetString(10),
                    InspectedAt = AsUtc(reader.GetDateTime(11))
                };
                results.Add(resultId, result);
                passage.Results.Add(result);
            }

            if (reader.IsDBNull(12))
                continue;
            result.Defects.Add(new DefectResponse { DefectId = reader.GetInt32(12), DefectType = reader.GetString(13), Location = reader.IsDBNull(14) ? null : reader.GetString(14), PinNumber = reader.IsDBNull(15) ? null : reader.GetInt32(15) });
        }

        // SQL이 지정한 회차 순서를 명시적으로 유지한다.
        return passages.Values.OrderByDescending(p => p.PassageId).ToArray();
    }

    // 최신은 DB 회차 번호가 가장 큰 기록이다. 현재 카메라 상태나 MCU 운전 상태를 뜻하지 않는다.
    public async Task<int?> GetLatestPassageIdAsync(CancellationToken cancellationToken)
    {
        await using var connection = await database.OpenAsync(cancellationToken);
        await using var command = new MySqlCommand("SELECT id FROM passages ORDER BY id DESC LIMIT 1", connection);
        var value = await command.ExecuteScalarAsync(cancellationToken);
        return value is null ? null : Convert.ToInt32(value);
    }

    public async Task<string?> GetImagePathAsync(int resultId, CancellationToken cancellationToken)
    {
        await using var connection = await database.OpenAsync(cancellationToken);
        await using var command = new MySqlCommand("SELECT image_path FROM inspection_results WHERE id = @id", connection);
        command.Parameters.AddWithValue("@id", resultId);
        var value = await command.ExecuteScalarAsync(cancellationToken);
        return value is null or DBNull ? null : Convert.ToString(value);
    }

    // 전달 설명서의 DATETIME(6) UTC 저장 규약에 따른다.
    private static DateTimeOffset AsUtc(DateTime value) => new(DateTime.SpecifyKind(value, DateTimeKind.Utc));
}
