// 여러 API 요청의 쓰기 순서를 맞추고 하나의 SQL 트랜잭션을 관리한다.
// 작업 종료와 검사 저장이 엇갈리지 않도록 동일한 MySQL 연결 잠금을 함께 사용한다.
using System.Globalization;
using Manufacturing.Server.Services;
using MySqlConnector;

namespace Manufacturing.Server.Data;

public sealed class InspectionWriteTransaction : IAsyncDisposable
{
    private const string LockName = "manufacturing.inspection-upload-v1";
    public MySqlConnection Connection { get; }
    public MySqlTransaction Transaction { get; }

    private bool committed;
    private InspectionWriteTransaction(MySqlConnection connection, MySqlTransaction transaction)
    {
        Connection = connection;
        Transaction = transaction;
    }

    public static async Task<InspectionWriteTransaction> OpenAsync(InspectionDatabase database, CancellationToken cancellationToken)
    {
        var connection = await database.OpenAsync(cancellationToken);
        bool acquired = false;
        try
        {
            // 같은 이름의 잠금을 2초까지 기다린다. 잠금 획득과 트랜잭션 생성은 같은 연결에서 수행한다.
            await using var command = new MySqlCommand("SELECT GET_LOCK(@name, 2)", connection);
            command.Parameters.AddWithValue("@name", LockName);
            object? value = await command.ExecuteScalarAsync(cancellationToken);
            if (value is null or DBNull || Convert.ToInt32(value, CultureInfo.InvariantCulture) != 1)
                throw new SubmissionSaveException(503, "STORAGE_BUSY", "다른 작업·검사 저장을 처리 중입니다. 같은 요청으로 재시도해 주세요.");
            acquired = true;
            return new(connection, await connection.BeginTransactionAsync(cancellationToken));
        }
        catch
        {
            try
            {
                if (acquired)
                    await ReleaseAsync(connection);
            }
            finally
            {
                await connection.DisposeAsync();
            }

            throw;
        }
    }

    public async Task CommitAsync(CancellationToken cancellationToken)
    {
        await Transaction.CommitAsync(cancellationToken);
        committed = true;
    }

    // await using 종료 시 커밋하지 않은 SQL을 롤백하고 연결 잠금을 해제한다. 이미지 파일 삭제는 담당하지 않는다.
    public async ValueTask DisposeAsync()
    {
        try
        {
            if (!committed)
                try
                {
                    await Transaction.RollbackAsync(CancellationToken.None);
                }
                catch (MySqlException)
                {
                }
        }
        finally
        {
            try
            {
                await Transaction.DisposeAsync();
                await ReleaseAsync(Connection);
            }
            finally
            {
                await Connection.DisposeAsync();
            }
        }
    }

    private static async Task ReleaseAsync(MySqlConnection connection)
    {
        if (connection.State != System.Data.ConnectionState.Open)
            return;
        await using var command = new MySqlCommand("SELECT RELEASE_LOCK(@name)", connection);
        command.Parameters.AddWithValue("@name", LockName);
        try
        {
            await command.ExecuteScalarAsync(CancellationToken.None);
        }
        catch (MySqlException)
        {
        }
    }
}
