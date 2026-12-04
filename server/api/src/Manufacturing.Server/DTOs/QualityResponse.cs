// 품질 현황·알림 계약. 기존 MFC 검사 조회 DTO는 변경하지 않는다.
using System.ComponentModel.DataAnnotations;
using System.Text.Json.Serialization;

namespace Manufacturing.Server.DTOs;

public sealed record QualityWindow(string Kind, string TimeBasis, int Minutes, DateTimeOffset Start, DateTimeOffset End);
public sealed record QualityItemResponse(
    string ComponentType, string DefectType, string? ProcessCode, string? ProcessName,
    string SampleStatus, string? Severity, int ValidCount, int DefectCount, int ExcludedCount,
    decimal? DefectRatePercent, decimal WarningPercent, decimal InspectionRequestPercent,
    QualityWindow Window, int MinimumCount, int? LastValidPassageId);
public sealed record QualitySummaryResponse(
    string DataSource, DateTimeOffset GeneratedAt, string PolicyStatus, IReadOnlyList<QualityItemResponse> Items);
public sealed record QualityAlertResponse(
    int AlertId, string ComponentType, string DefectType, string Severity, string Status,
    string Title, string Message, string? ProcessName, string CheckGuide,
    int ValidCount, int DefectCount, decimal DefectRatePercent, decimal ThresholdPercent,
    DateTimeOffset OccurredAt, DateTimeOffset? AcknowledgedAt, DateTimeOffset? ResolvedAt,
    QualityWindow Window, string PolicyStatus);
public sealed record QualityAlertsResponse(
    string DataSource, DateTimeOffset GeneratedAt, IReadOnlyList<QualityAlertResponse> Items);
public sealed record QualityEvaluationResponse(
    string Code, bool Saved, int CreatedCount, int UpdatedCount, QualitySummaryResponse Summary);
public sealed record QualityActionResponse(string Code, bool Saved, QualityAlertResponse Alert);

[JsonUnmappedMemberHandling(JsonUnmappedMemberHandling.Disallow)]
public sealed class QualityActionRequest
{
    [Required, RegularExpression("^[0-9a-f]{32}$")]
    public string? RequestId { get; init; }
    [Required, StringLength(64, MinimumLength = 1)]
    public string? Actor { get; init; }
    [Required, StringLength(1000, MinimumLength = 1)]
    public string? Note { get; init; }
}

// DB 행을 제품 단위로 모은 내부 자료. JOIN으로 반복된 핀 상세를 제품 수로 세지 않는다.
public sealed record QualitySample(int PassageId, string ComponentType, string? FinalJudgment, List<QualityChannel> Channels);
public sealed record QualityChannel(int ResultId, string Position, string Judgment, string Source, List<QualityDefect> Defects);
public sealed record QualityDefect(string Type, int? PinNumber);
public sealed record QualityAlertSnapshot(string PolicyStatus, QualityItemResponse Item);
