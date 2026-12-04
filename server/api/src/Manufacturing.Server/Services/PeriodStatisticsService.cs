using Manufacturing.Server.Data;
using Manufacturing.Server.DTOs;
using Manufacturing.Server.Repositories;
using MySqlConnector;

namespace Manufacturing.Server.Services;

public sealed class PeriodStatisticsService(PassageHistoryRepository repository, PeriodStatisticsCalculator calculator,
    ILogger<PeriodStatisticsService> logger)
{
    public async Task<PeriodStatisticsResponse> ReadAsync(PeriodStatisticsFilter filter, CancellationToken ct)
    {
        try
        {
            // 같은 읽기 트랜잭션의 전체 후보를 집계한다. 이미지 파일이나 목록 한 페이지만 세지 않는다.
            var read = await repository.ReadAsync(filter.History, ct, supportedOnly: true);
            return calculator.Calculate(read, filter, DateTimeOffset.UtcNow);
        }
        catch (MySqlException e)
        {
            logger.LogWarning("기간 통계 MySQL 실패. 오류 번호: {Number}", e.Number);
            throw new HistoryException(503, "STATISTICS_DATABASE_UNAVAILABLE", "DB 연결·조회 권한·검사 테이블을 확인해 주세요.");
        }
        catch (DatabaseAccessException e) { throw new HistoryException(503, e.Status, e.Message); }
        catch (HistoryException e) when (e.Code == "HISTORY_RESULT_LIMIT")
        { throw new HistoryException(503, "STATISTICS_RESULT_LIMIT", "조회 기간이 1만 제품을 초과했습니다. 기간·품종 조건을 좁혀 주세요."); }
        catch (Exception e) when (e is ArgumentException or FormatException or OverflowException)
        { throw new HistoryException(503, "STATISTICS_DATA_INVALID", "통계 설정·저장 자료를 확인해 주세요."); }
    }
}
