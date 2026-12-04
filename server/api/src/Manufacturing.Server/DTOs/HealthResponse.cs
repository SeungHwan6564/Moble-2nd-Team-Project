// 서버 상태 응답 형식이다. 실행 상태·DB 확인 상태·검사 저장 준비 상태를 구분한다.
namespace Manufacturing.Server.DTOs;

// 서버가 응답할 데이터 형식이다. 아직 검사 결과 DTO는 아니다.
public sealed class HealthResponse
{
    public string Service { get; init; } = "manufacturing-server";
    public string Status { get; init; } = "RUNNING";
    public string Message { get; init; } = "서버가 실행 중입니다. MySQL 연결은 DB 상태 API에서 확인해 주세요.";
    public DatabaseStatus Database { get; init; } = new();
    public bool ReadyForInspections { get; init; } = false;
}

public sealed class DatabaseStatus
{
    public string Engine { get; init; } = "mysql";
    public string Status { get; init; } = "NOT_CONFIGURED";
}
