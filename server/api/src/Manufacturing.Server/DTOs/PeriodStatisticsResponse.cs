// 기간 업무 통계: 알림 정책·평가와 독립적인 읽기 응답이다.
namespace Manufacturing.Server.DTOs;

public sealed record StatisticsCounts(int TotalCount, int PassCount, int DefectCount, int HoldCount, int PendingCount);
public sealed record StatisticsDefect(string DefectType, int ValidCount, int DefectCount, int ExcludedCount,
    decimal? DefectRatePercent, string SampleStatus);
public sealed record StatisticsComponent(string ComponentType, StatisticsCounts Counts, IReadOnlyList<StatisticsDefect> DefectTypes);
public sealed record StatisticsAggregate(StatisticsCounts Counts, IReadOnlyList<StatisticsComponent> Components);
public sealed record StatisticsDay(string Date, StatisticsCounts Counts, IReadOnlyList<StatisticsComponent> Components);
public sealed record PeriodStatisticsResponse(string DataSource, DateTimeOffset GeneratedAt, string TimeBasis,
    string Timezone, string FromDate, string ToDate, string SourceFilter, string? ComponentFilter,
    int MaximumDays, int MaximumProducts, int SnapshotMaxPassageId, string RefreshMode, string ValidityPolicy,
    StatisticsCounts Counts, IReadOnlyList<StatisticsComponent> Components, IReadOnlyList<StatisticsDay> Daily);
