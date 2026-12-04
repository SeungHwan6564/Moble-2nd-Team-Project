using Manufacturing.Server.DTOs;
using Manufacturing.Server.Services;
using Microsoft.Extensions.Configuration;

int checks = 0;
var policy = new QualityPolicy(60, 100, 3, 5, "TEMPORARY");
var calculator = new QualityCalculator();
var now = DateTimeOffset.Parse("2026-10-21T05:00:00Z");
void Check(bool condition, string name)
{
    if (!condition) throw new Exception(name);
    checks++;
}
QualitySample Sample(int id, bool module = false, bool pin = false, bool top = false) => new(
    id, module ? "RASPBERRY_PI_CAMERA_MODULE" : "MCP3008", pin || top ? "NG" : "OK",
    module ? [new(id * 10, "TOP", top ? "NG" : "OK", "VISION_PC", top ? [new("LENS_MISSING", null)] : [])] :
    [new(id * 10, "TOP", top ? "NG" : "OK", "VISION_PC", top ? [new("LABEL_MISSING", null)] : []),
     new(id * 10 + 1, "LEFT", pin ? "NG" : "OK", "VISION_PC", pin ? [new("PIN_MISSING", 3), new("PIN_MISSING", 6)] : []),
     new(id * 10 + 2, "RIGHT", pin ? "NG" : "OK", "VISION_PC", pin ? [new("PIN_MISSING", 9)] : [])]);
QualityItemResponse Item(IReadOnlyList<QualitySample> samples, int index = 1) => calculator.Calculate(samples, policy, now).Items[index];
var empty = Item([]);
Check(empty.SampleStatus == "COLLECTING" && empty.Severity is null && empty.DefectRatePercent is null, "자료 없음은 정상0%가 아님");
var samples = Enumerable.Range(1, 100).Select(i => Sample(i, pin: i <= 3)).ToArray();
var warning = Item(samples);
Check(warning.ValidCount == 100 && warning.DefectCount == 3, "좌우·여러핀을 제품1개로 집계");
Check(warning.DefectRatePercent == 3 && warning.Severity == "WARNING", "정확히3% 주의");
Check(warning.LastValidPassageId == 100, "새 자료 재발 판단용 제품 번호");
Check(Item(samples.Take(99).ToArray()).DefectRatePercent is null, "최소 수량99 미달");
Check(Item(Enumerable.Range(1, 100).Select(i => Sample(i, pin: i <= 5)).ToArray()).Severity == "INSPECTION_REQUEST", "정확히5% 점검");
Check(Item(Enumerable.Range(1, 100).Select(i => Sample(i, pin: i <= 2)).ToArray()).Severity == "NORMAL", "3% 미만 정상");
Check(Item(samples, 0).DefectCount == 0, "핀 불량을 라벨 불량으로 세지 않음");
Check(Item(samples, 2).ValidCount == 0, "품종별 분모 구분");
var modules = Enumerable.Range(1, 100).Select(i => Sample(i, module: true, top: i <= 5)).ToArray();
Check(Item(modules, 2).DefectCount == 5 && Item(modules, 2).ValidCount == 100, "카메라 모듈은 TOP만 유효");
Check(Item(Enumerable.Range(1, 100).Select(i => Sample(i, top: i <= 3)).ToArray(), 0).Severity == "WARNING", "라벨 누락 집계");
var excluded = new List<QualitySample>();
var hold = Sample(201) with { FinalJudgment = "UNDECIDABLE" }; excluded.Add(hold);
var pending = Sample(202); pending.Channels.RemoveAt(2); excluded.Add(pending);
var duplicate = Sample(203); duplicate.Channels.Add(duplicate.Channels[0]); excluded.Add(duplicate);
var wrongPin = Sample(204, pin: true); wrongPin.Channels[1].Defects.Add(new("PIN_MISSING", 9)); excluded.Add(wrongPin);
var wrongType = Sample(205, top: true); wrongType.Channels[0].Defects.Add(new("PIN_MISSING", 3)); excluded.Add(wrongType);
var noDetails = Sample(206, pin: true); noDetails.Channels[1].Defects.Clear(); excluded.Add(noDetails);
var passWithDetail = Sample(207); passWithDetail.Channels[1].Defects.Add(new("PIN_MISSING", 3)); excluded.Add(passWithDetail);
excluded.Add(Sample(208) with { FinalJudgment = "NG" });
var wrongSource = Sample(209); wrongSource.Channels[0] = wrongSource.Channels[0] with { Source = "SIMULATOR" }; excluded.Add(wrongSource);
// 제품 최종 판정 DEFECT와 유형별 유효 분모는 별개다. HOLD 채널이 있으면 기존 정책대로 제외한다.
var mixed = Sample(210, top: true); mixed.Channels[1] = mixed.Channels[1] with { Judgment = "UNDECIDABLE" }; excluded.Add(mixed);
Check(!QualityCalculator.IsValid(mixed, "VISION_PC"), "DEFECT 우선 제품도 HOLD 채널이 있으면 유형별 분모 제외");
var invalid = Item(samples.Concat(excluded).ToArray());
Check(invalid.ValidCount == 100 && invalid.ExcludedCount == excluded.Count, "HOLD·미완료·중복채널·불일치·잘못된 불량 제외");
Check(invalid.DefectCount == 3 && invalid.Severity == "WARNING", "제외자료를 양품·불량 분모에 섞지 않음");
Check(warning.Window.Start == now.AddMinutes(-60) && warning.Window.End == now, "UTC시간 구간");
Check(warning.ProcessCode == "LEAD_PROCESSING" && warning.ProcessName == "리드 가공 공정", "확정 핀 공정명");
var processItems = calculator.Calculate([], policy, now).Items;
Check(processItems[0].ProcessCode == "LABEL_APPLICATION" && processItems[0].ProcessName == "라벨 부착 공정", "표본 부족도 확정 라벨 공정명 제공");
Check(processItems[2].ProcessCode == "LENS_ASSEMBLY" && processItems[2].ProcessName == "렌즈 조립 공정", "확정 렌즈 공정명");
Check(policy.Fingerprint != (policy with { MinimumCount = 50 }).Fingerprint, "정책 변경 구분");
Check(policy.Fingerprint.Length == 64, "정책 SHA256 지문");
var configValues = new Dictionary<string, string?>
{
    ["QualityMonitoring:Enabled"] = "true", ["InspectionStorage:Enabled"] = "true",
    ["QualityMonitoring:WindowMinutes"] = "60", ["QualityMonitoring:MinimumCount"] = "100",
    ["QualityMonitoring:WarningPercent"] = "3", ["QualityMonitoring:InspectionRequestPercent"] = "5",
    ["QualityMonitoring:PolicyStatus"] = "TEMPORARY"
};
IConfiguration Config() => new ConfigurationBuilder().AddInMemoryCollection(configValues).Build();
Check(QualityPolicy.Read(Config(), true) == policy, "시험 정책 설정 읽기");
void Reject(string key, string value, string code, bool write = true)
{
    string? old = configValues[key]; configValues[key] = value;
    try { QualityPolicy.Read(Config(), write); throw new Exception("거절되지 않음"); }
    catch (QualityException e) { Check(e.Code == code, "잘못된 정책 거절: " + key); }
    finally { configValues[key] = old; }
}
Reject("QualityMonitoring:Enabled", "false", "QUALITY_DISABLED");
Reject("InspectionStorage:Enabled", "false", "STORAGE_DISABLED");
Reject("QualityMonitoring:WindowMinutes", "0", "QUALITY_POLICY_INVALID");
Reject("QualityMonitoring:MinimumCount", "10001", "QUALITY_POLICY_INVALID");
Reject("QualityMonitoring:WarningPercent", "5", "QUALITY_POLICY_INVALID");
Console.WriteLine($"품질 집계·정책 검증: {checks}건 통과");
