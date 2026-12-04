// 순수 집계 규칙. 같은 제품의 여러 누락 핀·좌우 불량은 핀 불량 제품 한 개다.
using Manufacturing.Server.DTOs;

namespace Manufacturing.Server.Services;

public sealed class QualityCalculator
{
    // 2026-10-23 확정한 점검 대상이다. 불량의 실제 발생 원인을 확정하는 매핑은 아니다.
    public static readonly (string Component, string DatabaseComponent, string Defect, string DatabaseDefect, string ProcessCode, string ProcessName)[] Types =
    [
        ("MCP3008", "MCP3008", "MCP_LABEL_MISSING", "LABEL_MISSING", "LABEL_APPLICATION", "라벨 부착 공정"),
        ("MCP3008", "MCP3008", "MCP_PIN_MISSING", "PIN_MISSING", "LEAD_PROCESSING", "리드 가공 공정"),
        ("CAMERA_MODULE", "RASPBERRY_PI_CAMERA_MODULE", "CAM_LENS_MISSING", "LENS_MISSING", "LENS_ASSEMBLY", "렌즈 조립 공정")
    ];

    public QualitySummaryResponse Calculate(IReadOnlyList<QualitySample> samples, QualityPolicy policy, DateTimeOffset now)
    {
        var window = new QualityWindow("TIME", "PASSAGE_CREATED_AT_UTC", policy.WindowMinutes,
            now.AddMinutes(-policy.WindowMinutes), now);
        var items = Types.Select(type =>
        {
            var candidates = samples.Where(p => p.ComponentType == type.DatabaseComponent).ToArray();
            var valid = candidates.Where(p => IsValid(p)).ToArray();
            int bad = valid.Count(p => p.Channels.Any(c => c.Defects.Any(d => d.Type == type.DatabaseDefect)));
            bool ready = valid.Length >= policy.MinimumCount;
            decimal? rate = ready ? 100m * bad / valid.Length : null;
            string? severity = !ready ? null : rate >= policy.InspectionRequestPercent ? "INSPECTION_REQUEST"
                : rate >= policy.WarningPercent ? "WARNING" : "NORMAL";
            return new QualityItemResponse(type.Component, type.Defect, type.ProcessCode, type.ProcessName,
                ready ? "READY" : "COLLECTING", severity, valid.Length, bad, candidates.Length - valid.Length,
                rate, policy.WarningPercent, policy.InspectionRequestPercent, window, policy.MinimumCount,
                valid.Length == 0 ? null : valid.Max(p => p.PassageId));
        }).ToArray();
        return new("DATABASE", now, policy.PolicyStatus, items);
    }

    public static bool IsValid(QualitySample sample, string expectedSource = "VISION_PC")
    {
        if (sample.FinalJudgment is not ("OK" or "NG")) return false;
        string[] roles = sample.ComponentType == "MCP3008" ? ["TOP", "LEFT", "RIGHT"] : ["TOP"];
        if (sample.Channels.Count != roles.Length || roles.Any(role => sample.Channels.Count(c => c.Position == role) != 1))
            return false;
        foreach (var channel in sample.Channels)
        {
            if (channel.Source != expectedSource || channel.Judgment is not ("OK" or "NG")) return false;
            if (channel.Judgment == "OK")
            {
                if (channel.Defects.Count != 0) return false;
                continue;
            }
            if (channel.Defects.Count == 0) return false;
            foreach (var defect in channel.Defects)
            {
                if (channel.Position == "TOP")
                {
                    string expected = sample.ComponentType == "MCP3008" ? "LABEL_MISSING" : "LENS_MISSING";
                    if (defect.Type != expected || defect.PinNumber is not null) return false;
                }
                else
                {
                    int first = channel.Position == "LEFT" ? 1 : 9;
                    if (defect.Type != "PIN_MISSING" || defect.PinNumber is null ||
                        defect.PinNumber < first || defect.PinNumber > first + 7) return false;
                }
            }
        }
        // 최종 판정과 채널이 충돌하거나 필수 채널이 불완전하면 양품 분모에 섞지 않는다.
        return sample.FinalJudgment == (sample.Channels.Any(c => c.Judgment == "NG") ? "NG" : "OK");
    }
}
