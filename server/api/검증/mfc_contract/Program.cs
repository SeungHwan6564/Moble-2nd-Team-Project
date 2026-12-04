using Manufacturing.Server.Services;
using Manufacturing.Server.DTOs;
using Microsoft.Extensions.Configuration;
using Microsoft.AspNetCore.Hosting;
using Microsoft.Extensions.FileProviders;
var service = new InspectionResultMapper();
int count = 0;
void Check(bool value) { if (!value) throw new Exception($"검증 실패 {count+1}"); count++; }
PassageResponse Passage(string product = "MCP3008", string? final = "NG") => new() { PassageId = 17, ComponentType = product, FinalJudgment = final };
InspectionResultResponse Result(int id, string role, string judgment = "OK", string? path = "test.bmp") => new() { ResultId = id, Position = role, Judgment = judgment, ImagePath = path, InspectedAt = DateTimeOffset.UtcNow };
var p = Passage(); p.Results.Add(Result(1,"TOP")); p.Results.Add(Result(2,"LEFT","NG"));p.Results.Add(Result(3,"RIGHT"));
p.Results[1].Defects.Add(new() { DefectType="PIN_MISSING", PinNumber=3 });
p.Results[1].Defects.Add(new() { DefectType="PIN_MISSING", PinNumber=6 });
var mapped=service.FromDatabase(p);
Check(mapped.DataSource=="DATABASE" && mapped.InspectionId=="passage:17" && mapped.PassageId==17);
Check(mapped.ExecutionStatus=="COMPLETED" && mapped.FinalJudgment=="DEFECT");
Check(mapped.Cameras[1].MissingPinNumbers.SequenceEqual(new[]{3,6}) && mapped.Cameras[1].DefectCodes.SequenceEqual(new[]{"MCP_PIN_MISSING"}));
Check(mapped.Cameras[2].ImageUrl=="/api/v1/mfc/images/3");
var inconsistent = Passage(final: "OK"); inconsistent.Results.AddRange(p.Results); Check(service.FromDatabase(inconsistent).FinalJudgment=="HOLD");
var mixed = Passage(); mixed.Results.Add(Result(10,"TOP","NG")); mixed.Results[0].Defects.Add(new(){DefectType="LABEL_MISSING"});
mixed.Results.Add(Result(11,"LEFT","UNDECIDABLE")); mixed.Results.Add(Result(12,"RIGHT"));
var mixedView=service.FromDatabase(mixed);
Check(mixedView.FinalJudgment=="DEFECT" && mixedView.ExecutionStatus=="COMPLETED");
Check(mixedView.Cameras[1].Status=="HOLD" && mixedView.Cameras[0].DefectCodes.SequenceEqual(new[]{"MCP_LABEL_MISSING"}));
var historical=Passage(final:"UNDECIDABLE"); historical.Results.AddRange(mixed.Results);
Check(service.FromDatabase(historical).FinalJudgment=="HOLD"); // 과거 저장 판정의 임의 승격 금지.
mixed.Results.Add(Result(13,"LEFT","OK")); Check(service.FromDatabase(mixed).FinalJudgment=="HOLD"); // 중복 자료 오류 유지.
var held=Passage(final:"UNDECIDABLE"); held.Results.Add(Result(14,"TOP","UNDECIDABLE")); held.Results.Add(Result(15,"LEFT")); held.Results.Add(Result(16,"RIGHT"));
Check(service.FromDatabase(held).FinalJudgment=="HOLD");
p.Results.RemoveAt(2);mapped=service.FromDatabase(p);
Check(mapped.ExecutionStatus=="PENDING" && mapped.FinalJudgment==null && mapped.Cameras[2].ImageUrl==null);
p.Results.Add(Result(4,"LEFT"));mapped=service.FromDatabase(p);Check(mapped.Cameras[1].Status=="HOLD" && mapped.Cameras[1].ImageUrl==null);
p=Passage("RASPBERRY_PI_CAMERA_MODULE","OK");p.Results.Add(Result(5,"TOP"));mapped=service.FromDatabase(p);
Check(mapped.ComponentType=="CAMERA_MODULE" && mapped.FinalJudgment=="PASS" && mapped.Cameras[1].Status=="NOT_REQUIRED");
p.Results[0].Defects.Add(new(){DefectType="LENS_MISSING"});
Check(service.FromDatabase(p).Cameras[0].DefectCodes[0]=="CAM_LENS_MISSING");
p=Passage("UNKNOWN","UNDECIDABLE");p.Results.Add(Result(50,"TOP","UNDECIDABLE"));mapped=service.FromDatabase(p);
Check(mapped.ComponentType=="UNKNOWN" && mapped.FinalJudgment=="HOLD" && mapped.ExecutionStatus=="COMPLETED");
Check(mapped.Cameras[0].ImageUrl=="/api/v1/mfc/images/50" && mapped.Cameras[1].Status=="NOT_REQUIRED" && mapped.Cameras[2].Status=="NOT_REQUIRED");
var folder=Path.Combine(Path.GetTempPath(), "mfc-images-"+Guid.NewGuid().ToString("N"));Directory.CreateDirectory(folder);
try {
 File.WriteAllBytes(Path.Combine(folder,"a.bmp"),new MfcDemoService().DemoImage("TOP"));File.WriteAllText(Path.Combine(folder,"secret.txt"),"not an image");
 var config=new ConfigurationBuilder().AddInMemoryCollection(new Dictionary<string,string?> { ["InspectionImages:RootPath"]=folder }).Build();
 var images=new InspectionImageService(config,new Env());
 Check(images.Resolve("a.bmp")==Path.Combine(folder,"a.bmp"));
 foreach(var invalid in new[]{"../a.bmp","sub/../../a.bmp","/a.bmp","C:/a.bmp","sub\\a.bmp","secret.txt","missing.bmp","a.bmp/"}) Check(images.Resolve(invalid)==null);
 Check(new InspectionImageService(new ConfigurationBuilder().Build(),new Env()).Resolve("a.bmp")==null);
} finally { foreach(var file in Directory.GetFiles(folder))File.Delete(file);Directory.Delete(folder); }
Console.WriteLine($"MFC 변환·이미지 경로 검증: {count}건 통과");
sealed class Env : IWebHostEnvironment {
 public string ApplicationName{get;set;}="Checks";public string EnvironmentName{get;set;}="Production";
 public string ContentRootPath{get;set;}=Directory.GetCurrentDirectory(); public string WebRootPath{get;set;}="";
 public IFileProvider ContentRootFileProvider{get;set;}=new NullFileProvider();public IFileProvider WebRootFileProvider{get;set;}=new NullFileProvider();
}
