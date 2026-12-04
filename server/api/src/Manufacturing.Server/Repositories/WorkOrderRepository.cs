// 생산 작업의 SQL 조회·추가·수정만 담당한다. 시작 가능 여부·중복 요청의 의미·상태 전이는 Service가 판단한다.
// 쓰기 메서드는 Service가 연 동일 트랜잭션을 받는다. 조회 후 갱신 사이에 다른 저장이 끼어들지 않게 한다.
using Manufacturing.Server.Data;
using Manufacturing.Server.DTOs;
using MySqlConnector;

namespace Manufacturing.Server.Repositories;

public sealed class WorkOrderRepository(InspectionDatabase database)
{
    private const string Columns = "id,name,recipe_version,status,started_at,ended_at,created_at";
    public async Task<WorkOrderResponse?> GetAsync(int id, CancellationToken ct)
    {
        await using var connection = await database.OpenAsync(ct);
        return await FindAsync(connection, null, id, false, ct);
    }

    public async Task<IReadOnlyList<WorkOrderResponse>> GetRunningAsync(CancellationToken ct)
    {
        await using var connection = await database.OpenAsync(ct);
        return await RunningAsync(connection, null, ct);
    }

    // 동일 요청의 DB 행과 지문을 반환한다. 같은 요청으로 인정할지는 Service가 결정한다.
    public async Task<(WorkOrderResponse WorkOrder, string PayloadHash)?> FindStartRequestAsync(
        InspectionWriteTransaction unit, string requestId, CancellationToken ct)
    {
        await using var command = Command(unit.Connection, unit.Transaction,
            $"SELECT {Columns},payload_hash FROM work_orders WHERE request_id=@request", ("@request", requestId));
        await using var reader = await command.ExecuteReaderAsync(ct);
        return await reader.ReadAsync(ct) ? (Read(reader), reader.GetString(7)) : null;
    }

    public Task<IReadOnlyList<WorkOrderResponse>> GetRunningAsync(InspectionWriteTransaction unit, CancellationToken ct)
        => RunningAsync(unit.Connection, unit.Transaction, ct);

    public Task<WorkOrderResponse?> FindForUpdateAsync(InspectionWriteTransaction unit, int id, CancellationToken ct)
        => FindAsync(unit.Connection, unit.Transaction, id, true, ct);

    public async Task<int> InsertAsync(InspectionWriteTransaction unit, string name, string? recipe,
        string requestId, string hash, DateTime now, CancellationToken ct)
    {
        await using var insert = Command(unit.Connection, unit.Transaction, """
            INSERT INTO work_orders (name,recipe_version,started_at,created_at,request_id,payload_hash,status)
            VALUES (@name,@recipe,@now,@now,@request,@hash,'RUNNING')
            """, ("@name", name), ("@recipe", recipe), ("@now", now), ("@request", requestId), ("@hash", hash));
        await insert.ExecuteNonQueryAsync(ct);
        return checked((int)insert.LastInsertedId);
    }

    public async Task FinishAsync(InspectionWriteTransaction unit, int id, DateTime now, CancellationToken ct)
    {
        await using var update = Command(unit.Connection, unit.Transaction,
            "UPDATE work_orders SET status='COMPLETED',ended_at=@now WHERE id=@id", ("@now", now), ("@id", id));
        await update.ExecuteNonQueryAsync(ct);
    }

    private static async Task<WorkOrderResponse?> FindAsync(MySqlConnection connection, MySqlTransaction? transaction,
        int id, bool forUpdate, CancellationToken ct)
    {
        await using var command = Command(connection, transaction,
            $"SELECT {Columns} FROM work_orders WHERE id=@id" + (forUpdate ? " FOR UPDATE" : ""), ("@id", id));
        await using var reader = await command.ExecuteReaderAsync(ct);
        return await reader.ReadAsync(ct) ? Read(reader) : null;
    }

    private static async Task<IReadOnlyList<WorkOrderResponse>> RunningAsync(MySqlConnection connection, MySqlTransaction? transaction, CancellationToken ct)
    {
        // 동시 진행 규칙 위반을 확인하기 위해 두 건까지만 읽는다. 임의의 한 건을 선택하지 않는다.
        await using var cmd = Command(connection, transaction, $"SELECT {Columns} FROM work_orders WHERE status='RUNNING' ORDER BY id LIMIT 2");
        await using var reader = await cmd.ExecuteReaderAsync(ct);
        var rows = new List<WorkOrderResponse>();
        while (await reader.ReadAsync(ct)) rows.Add(Read(reader));
        return rows;
    }

    // 요청 값은 SQL 문자열에 붙이지 않고 매개변수로 전달한다.
    private static MySqlCommand Command(MySqlConnection connection, MySqlTransaction? transaction, string sql, params (string Key, object? Value)[] values)
    {
        var command = new MySqlCommand(sql, connection, transaction);
        foreach (var (key, value) in values)
            command.Parameters.AddWithValue(key, value ?? DBNull.Value);
        return command;
    }

    private static WorkOrderResponse Read(MySqlDataReader reader) => new(
        reader.GetInt32(0),
        reader.GetString(1),
        reader.IsDBNull(2) ? null : reader.GetString(2),
        reader.GetString(3),
        Utc(reader.GetDateTime(4)),
        reader.IsDBNull(5) ? null : Utc(reader.GetDateTime(5)),
        Utc(reader.GetDateTime(6))
    );
    private static DateTimeOffset Utc(DateTime value) => new(DateTime.SpecifyKind(value, DateTimeKind.Utc));
}
