// API 프로세스 안의 선택적 주기 평가다. OS 서비스 등록이나 MCU 제어가 아니다.
namespace Manufacturing.Server.Services;

public sealed class QualityMonitorWorker(IConfiguration configuration, IServiceScopeFactory scopes,
    ILogger<QualityMonitorWorker> logger) : BackgroundService
{
    protected override async Task ExecuteAsync(CancellationToken stoppingToken)
    {
        if (!configuration.GetValue<bool>("QualityMonitoring:Enabled") ||
            !configuration.GetValue<bool>("QualityMonitoring:AutoEvaluate")) return;
        if (!configuration.GetValue<bool>("InspectionStorage:Enabled"))
        {
            logger.LogWarning("품질 자동 평가에는 InspectionStorage:Enabled=true가 필요합니다.");
            return;
        }
        if (!int.TryParse(configuration["QualityMonitoring:EvaluationIntervalSeconds"], out int seconds) || seconds is < 1 or > 3600)
        {
            logger.LogWarning("품질 자동 평가 간격은 1~3600초여야 합니다.");
            return;
        }
        using var timer = new PeriodicTimer(TimeSpan.FromSeconds(seconds));
        try
        {
            do
            {
                try
                {
                    using var scope = scopes.CreateScope();
                    await scope.ServiceProvider.GetRequiredService<QualityService>().EvaluateAsync(stoppingToken);
                }
                catch (QualityException error)
                {
                    logger.LogWarning("품질 주기 평가 보류. 코드: {Code}", error.Code);
                }
            } while (await timer.WaitForNextTickAsync(stoppingToken));
        }
        catch (OperationCanceledException) when (stoppingToken.IsCancellationRequested) { }
    }
}
