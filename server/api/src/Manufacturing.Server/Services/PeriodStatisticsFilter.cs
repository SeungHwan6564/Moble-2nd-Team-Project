using Microsoft.AspNetCore.Http;

namespace Manufacturing.Server.Services;

public sealed record PeriodStatisticsFilter(PassageHistoryFilter History)
{
    public const int MaximumDays = 31;
    public static PeriodStatisticsFilter Parse(IQueryCollection query)
    {
        string[] allowed = ["from_date", "to_date", "component_type", "source"];
        if (query.Any(p => !allowed.Contains(p.Key, StringComparer.Ordinal)))
            throw new HistoryException(400, "INVALID_STATISTICS_FILTER", "기간 통계는 날짜·품종·출처 조건만 지원합니다.");
        PassageHistoryFilter history;
        try { history = PassageHistoryFilter.Parse(query, false); }
        catch (HistoryException e) { throw new HistoryException(400, "INVALID_STATISTICS_FILTER", e.Message); }
        if (history.To.DayNumber - history.From.DayNumber + 1 > MaximumDays)
            throw new HistoryException(400, "STATISTICS_RANGE_LIMIT", "시작일·종료일을 포함해 최대 31일씩 조회해 주세요.");
        return new(history);
    }
}
