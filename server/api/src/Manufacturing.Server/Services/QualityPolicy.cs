// 사용자가 승인한 로컬 시험용 임시 정책이다. 운영 기준 확정과 구분한다.
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;

namespace Manufacturing.Server.Services;

public sealed record QualityPolicy(int WindowMinutes, int MinimumCount, decimal WarningPercent,
    decimal InspectionRequestPercent, string PolicyStatus)
{
    // 설정이 바뀌면 다른 규칙으로 기록하여 기존 알림의 기준을 덮어쓰지 않는다.
    public string Fingerprint => Convert.ToHexString(SHA256.HashData(Encoding.UTF8.GetBytes(
        JsonSerializer.Serialize(new { Version = 1, WindowMinutes, MinimumCount, WarningPercent,
            InspectionRequestPercent, PolicyStatus })))).ToLowerInvariant();

    public static QualityPolicy Read(IConfiguration configuration, bool write)
    {
        if (!configuration.GetValue<bool>("QualityMonitoring:Enabled"))
            throw new QualityException(503, "QUALITY_DISABLED", "품질 집계·알림 기능이 비활성화되어 있습니다.");
        if (write && !configuration.GetValue<bool>("InspectionStorage:Enabled"))
            throw new QualityException(503, "STORAGE_DISABLED", "품질 알림 기록에는 저장 활성화가 필요합니다.");
        var policy = new QualityPolicy(configuration.GetValue<int>("QualityMonitoring:WindowMinutes"),
            configuration.GetValue<int>("QualityMonitoring:MinimumCount"),
            configuration.GetValue<decimal>("QualityMonitoring:WarningPercent"),
            configuration.GetValue<decimal>("QualityMonitoring:InspectionRequestPercent"),
            configuration["QualityMonitoring:PolicyStatus"] ?? "");
        if (policy.WindowMinutes is < 1 or > 10080 || policy.MinimumCount is < 1 or > 10000 ||
            policy.WarningPercent <= 0 || policy.InspectionRequestPercent <= policy.WarningPercent ||
            policy.InspectionRequestPercent > 100 || string.IsNullOrWhiteSpace(policy.PolicyStatus) || policy.PolicyStatus.Length > 64)
            throw new QualityException(503, "QUALITY_POLICY_INVALID", "집계 구간·최소 수량·3%/5% 등 품질 정책 설정을 확인해 주세요.");
        return policy;
    }
}

public sealed class QualityException(int httpStatus, string code, string message) : Exception(message)
{
    public int HttpStatus { get; } = httpStatus;
    public string Code { get; } = code;
}
