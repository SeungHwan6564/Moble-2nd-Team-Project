// 설정에 따라 MySQL 연결을 연다. DB 계정·테이블 생성이나 검사 규칙 처리는 담당하지 않는다.
using MySqlConnector;

namespace Manufacturing.Server.Data;

// 접속 정보는 로컬 설정 또는 환경변수에서 읽는다. DB·테이블을 생성하지 않는다.
public sealed class InspectionDatabase(IConfiguration configuration)
{
    public bool IsConfigured => !string.IsNullOrWhiteSpace(configuration.GetConnectionString("InspectionDb"));

    public async Task<MySqlConnection> OpenAsync(CancellationToken cancellationToken)
    {
        var value = configuration.GetConnectionString("InspectionDb");
        if (string.IsNullOrWhiteSpace(value))
            throw new DatabaseAccessException("NOT_CONFIGURED", "MySQL 접속 정보가 아직 설정되지 않았습니다.");
        var settings = new MySqlConnectionStringBuilder(value);
        if (string.IsNullOrWhiteSpace(settings.Server) || string.IsNullOrWhiteSpace(settings.Database) || string.IsNullOrWhiteSpace(settings.UserID))
            throw new DatabaseAccessException("INVALID_CONFIGURATION", "MySQL 주소·DB 이름·계정 설정을 확인해 주세요.");
        // 연결 장애가 오래 화면 응답을 막지 않도록 대기 시간을 제한한다.
        settings.ConnectionTimeout = 3;
        settings.DefaultCommandTimeout = 5;
        var connection = new MySqlConnection(settings.ConnectionString);
        try
        {
            await connection.OpenAsync(cancellationToken);
            return connection;
        }
        catch
        {
            await connection.DisposeAsync();
            throw;
        }
    }
}

public sealed class DatabaseAccessException(string status, string message) : Exception(message)
{
    public string Status { get; } = status;
}
