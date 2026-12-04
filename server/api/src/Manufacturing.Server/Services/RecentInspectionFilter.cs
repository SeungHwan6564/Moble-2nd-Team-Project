// 최근 목록은 날짜/페이지 검색과 별개다. 제한된 개수만 받아 UI 주기 조회 비용을 제한한다.
using System.Globalization;
using Microsoft.AspNetCore.Http;

namespace Manufacturing.Server.Services;

public static class RecentInspectionFilter
{
    public const int MaximumCount = 50;
    public static int? ParseLimit(IQueryCollection query)
    {
        if (query.Count == 0) return MaximumCount;
        if (query.Count != 1 || query.Single().Key != "limit" ||
            !query.TryGetValue("limit", out var value) || value.Count != 1 ||
            !int.TryParse(value[0], NumberStyles.None, CultureInfo.InvariantCulture, out int limit) ||
            limit < 1 || limit > MaximumCount) return null;
        return limit;
    }
}
