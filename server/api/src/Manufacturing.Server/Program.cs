// 서버 시작점: 설정과 처리 클래스를 등록하고 HTTP 요청을 Controller에 연결한다.
// YOLO·OpenCV 검출은 검사 PC가 수행하며, 이 서버는 결과 수신·검증·저장·조회를 담당한다.
using System.Text.Encodings.Web;
using System.Text.Unicode;
using Microsoft.AspNetCore.Mvc;
using Manufacturing.Server.Data;
using Manufacturing.Server.Repositories;
using Manufacturing.Server.Services;

var builder = WebApplication.CreateBuilder(args);
// PC·라파에서 같은 콘솔 로그를 사용한다. Windows 이벤트 로그 권한은 요구하지 않는다.
builder.Logging.ClearProviders();
builder.Logging.AddConsole();
// 기본 설정에 Local 설정을 덧붙이고 환경 변수·실행 인수를 우선 적용한다. Local 변경 후에는 재시작한다.
builder.Configuration.AddJsonFile("appsettings.Local.json", optional: true, reloadOnChange: false).AddEnvironmentVariables().AddCommandLine(args);
// 요청마다 필요한 처리 객체를 제공하도록 등록한다. 등록 시점에 DB 연결이나 검출을 시작하지 않는다.
builder.Services.AddScoped<InspectionDatabase>();
builder.Services.AddScoped<InspectionRepository>();
builder.Services.AddScoped<PassageHistoryRepository>();
builder.Services.AddScoped<PassageHistoryService>();
builder.Services.AddScoped<PeriodStatisticsCalculator>();
builder.Services.AddScoped<PeriodStatisticsService>();
builder.Services.AddScoped<WorkOrderRepository>();
builder.Services.AddScoped<WorkOrderService>();
builder.Services.AddScoped<InspectionQueryService>();
builder.Services.AddScoped<InspectionBundleService>();
builder.Services.AddScoped<InspectionSubmissionService>();
builder.Services.AddScoped<InspectionSubmissionSaveService>();
builder.Services.AddScoped<InspectionImageStorageService>();
builder.Services.AddScoped<IInspectionSubmissionRepository, InspectionSubmissionRepository>();
// 공통 결과 변환과 시험용 자료 생성을 분리한다. 실제 이력·통계는 Mapper만 사용한다.
builder.Services.AddScoped<InspectionResultMapper>();
builder.Services.AddScoped<MfcDemoService>();
builder.Services.AddScoped<InspectionImageService>();
builder.Services.AddScoped<QualityRepository>();
builder.Services.AddScoped<QualityCalculator>();
builder.Services.AddScoped<QualityService>();
builder.Services.AddHostedService<QualityMonitorWorker>();
// JSON의 한글을 읽기 쉽게 출력하고 Controller의 API를 등록한다.
builder.Services.AddControllers().AddJsonOptions(options =>
{
    options.JsonSerializerOptions.PropertyNamingPolicy = System.Text.Json.JsonNamingPolicy.SnakeCaseLower;
    options.JsonSerializerOptions.Encoder = JavaScriptEncoder.Create(UnicodeRanges.All);
}).ConfigureApiBehaviorOptions(options =>
{
    options.SuppressMapClientErrors = true;
    // 바인딩·JSON 문법 오류의 내부 영어 메시지는 한글 안내로 바꾼다.
    options.InvalidModelStateResponseFactory = context =>
    {
        var errors = context.ModelState.Where(item => item.Value?.Errors.Count > 0).ToDictionary(
            item => string.IsNullOrEmpty(item.Key) ? "body" : item.Key,
            item => item.Value!.Errors.Select(error => error.ErrorMessage.Any(character => character >= '\uAC00' && character <= '\uD7A3') ? error.ErrorMessage : "JSON 형식과 필수 항목·자료형을 확인해 주세요.").ToArray()
        );
        return new BadRequestObjectResult(new { code = "INVALID_REQUEST", message = "검사 요청이 올바르지 않습니다. 저장하지 않았습니다.", saved = false, errors });
    };
});
var app = builder.Build();
// 주소나 요청 방식 오류도 JSON으로 응답한다. 405의 Allow 헤더는 유지한다.
app.UseStatusCodePages(async context =>
{
    var response = context.HttpContext.Response;
    var message = response.StatusCode switch
    {
        404 => "요청한 API 주소가 없습니다.",
        405 => "이 주소에서 지원하지 않는 요청 방식입니다.",
        415 => "Content-Type을 application/json으로 보내 주세요.",
        413 => "요청 본문이 허용 크기를 초과했습니다.",
        _ => "요청을 처리하지 못했습니다."
    };
    await response.WriteAsJsonAsync(new { code = response.StatusCode, message });
});
app.MapGet("/", () => Results.Redirect("/api/v1/health"));
app.MapControllers();
app.Run();
