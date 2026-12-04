// Controller의 조회 요청을 Repository로 전달하고 DB 오류를 공통 안내로 바꾼다.
// 로그에는 접속 정보가 담길 수 있는 예외 전문 대신 오류 번호만 남긴다.
using Manufacturing.Server.Data;
using Manufacturing.Server.DTOs;
using Manufacturing.Server.Repositories;
using MySqlConnector;

namespace Manufacturing.Server.Services;

public sealed class InspectionQueryService(InspectionRepository repository, ILogger<InspectionQueryService> logger)
{
    public Task CheckConnectionAsync(CancellationToken cancellationToken) => ExecuteAsync(async () =>
    {
        await repository.CheckConnectionAsync(cancellationToken);
        return true;
    });
    public Task<PassageResponse?> GetPassageAsync(int passageId, CancellationToken cancellationToken) => ExecuteAsync(() => repository.GetPassageAsync(passageId, cancellationToken));
    public Task<int?> GetLatestPassageIdAsync(CancellationToken cancellationToken) => ExecuteAsync(() => repository.GetLatestPassageIdAsync(cancellationToken));
    public Task<IReadOnlyList<PassageResponse>> GetRecentPassagesAsync(int limit, CancellationToken cancellationToken) => ExecuteAsync(() => repository.GetRecentPassagesAsync(limit, cancellationToken));
    public Task<string?> GetImagePathAsync(int resultId, CancellationToken cancellationToken) => ExecuteAsync(() => repository.GetImagePathAsync(resultId, cancellationToken));
    private async Task<T> ExecuteAsync<T>(Func<Task<T>> query)
    {
        try
        {
            return await query();
        }
        catch (MySqlException error)
        {
            // 예외 본문에는 접속 정보가 포함될 수 있어 번호만 기록한다.
            logger.LogWarning("MySQL 요청 실패. 오류 번호: {Number}", error.Number);
            throw new DatabaseAccessException("UNAVAILABLE", "MySQL 연결·권한·테이블 구성을 확인해 주세요.");
        }
        catch (Exception error) when (error is ArgumentException or FormatException or OverflowException)
        {
            throw new DatabaseAccessException("INVALID_CONFIGURATION", "MySQL 접속 설정 형식이 올바르지 않습니다.");
        }
    }
}
