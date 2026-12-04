// 기존 제품 판정과 품질 유효성 규칙을 재사용한다. 핀·채널 개수로 제품 수를 늘리지 않는다.
using System.Globalization;
using Manufacturing.Server.DTOs;

namespace Manufacturing.Server.Services;

public sealed class PeriodStatisticsCalculator(InspectionResultMapper views)
{
    public PeriodStatisticsResponse Calculate(HistoryRead read, PeriodStatisticsFilter filter, DateTimeOffset now)
    {
        var h = filter.History;
        var rows = read.Passages.Select(row => new Row(row, views.FromDatabase(row.Passage))).ToArray();
        var total = Aggregate(rows, h.Component);
        var days = new List<StatisticsDay>();
        for (var day = h.From; day <= h.To; day = day.AddDays(1))
        {
            var part = Aggregate(rows.Where(row => DateOnly.FromDateTime(row.Data.Passage.CreatedAt
                .ToOffset(TimeSpan.FromHours(9)).DateTime) == day).ToArray(), h.Component);
            days.Add(new(day.ToString("yyyy-MM-dd", CultureInfo.InvariantCulture), part.Counts, part.Components));
        }
        return new("DATABASE", now, "PASSAGE_CREATED_AT_UTC", "Asia/Seoul",
            h.From.ToString("yyyy-MM-dd", CultureInfo.InvariantCulture), h.To.ToString("yyyy-MM-dd", CultureInfo.InvariantCulture),
            h.Source, h.Component, PeriodStatisticsFilter.MaximumDays, 10000, read.SnapshotMaxPassageId,
            "MANUAL", "WHOLE_PRODUCT_VALID_REQUIRED", total.Counts, total.Components, days);
    }

    private static StatisticsAggregate Aggregate(IReadOnlyList<Row> rows, string? component)
    {
        // 미인식 보류도 전체/일별 수량에 포함한다. 확정 품종의 불량률 분모로는 섞지 않는다.
        string[] names = component is null ? ["MCP3008", "CAMERA_MODULE", "UNKNOWN"] : [component];
        var groups = names.Select(name =>
        {
            var candidates = rows.Where(r => r.View.ComponentType == name).ToArray();
            var valid = candidates.Where(Valid).ToArray();
            var types = QualityCalculator.Types.Where(t => t.Component == name).Select(t =>
            {
                int bad = valid.Count(r => r.Data.Passage.Results.Any(c => c.Defects.Any(d => d.DefectType == t.DatabaseDefect)));
                return new StatisticsDefect(t.Defect, valid.Length, bad, candidates.Length - valid.Length,
                    valid.Length == 0 ? null : 100m * bad / valid.Length, valid.Length == 0 ? "NO_VALID_DATA" : "AVAILABLE");
            }).ToArray();
            return new StatisticsComponent(name, Counts(candidates), types);
        }).ToArray();
        return new(Counts(rows), groups);
    }

    private static bool Valid(Row row)
    {
        // 기존 60분 감시와 동일하게 필수 채널 HOLD/불완전·모순·오류는 모든 유형에서 제외.
        // 제품 최종 판정이 DEFECT여도 다른 채널이 HOLD면 이 엄격한 유형별 분모에는 넣지 않는다.
        // 통계는 최소100개 조건 없이 비율을 제공하고, 시험 출처는 명시 선택한 경우만 허용한다.
        if (row.Data.Source is not ("VISION_PC" or "SIMULATOR")) return false;
        var p = row.Data.Passage;
        var sample = new QualitySample(p.PassageId, p.ComponentType, p.FinalJudgment,
            p.Results.Select(c => new QualityChannel(c.ResultId, c.Position, c.Judgment, c.Source ?? "",
                c.Defects.Select(d => new QualityDefect(d.DefectType, d.PinNumber)).ToList())).ToList());
        return QualityCalculator.IsValid(sample, row.Data.Source);
    }

    private static StatisticsCounts Counts(IReadOnlyList<Row> rows) => new(rows.Count,
        rows.Count(r => r.View.ExecutionStatus == "COMPLETED" && r.View.FinalJudgment == "PASS"),
        rows.Count(r => r.View.ExecutionStatus == "COMPLETED" && r.View.FinalJudgment == "DEFECT"),
        rows.Count(r => r.View.ExecutionStatus == "COMPLETED" && r.View.FinalJudgment == "HOLD"),
        rows.Count(r => r.View.ExecutionStatus != "COMPLETED"));
    private sealed record Row(HistoryPassage Data, MfcInspectionResponse View);
}
