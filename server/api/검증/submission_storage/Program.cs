using System.Security.Cryptography;
using Manufacturing.Server.DTOs;
using Manufacturing.Server.Repositories;
using Manufacturing.Server.Services;
using Microsoft.AspNetCore.Hosting;
using Microsoft.Extensions.Configuration;
using Microsoft.Extensions.FileProviders;
using Microsoft.Extensions.Logging.Abstractions;

// 시험 실행 인자가 빠지면 사용법만 표시한다. 개발 PC의 JIT 디버거를 띄우지 않는다.
if (args.Length != 1)
{
    Console.Error.WriteLine("프로젝트 루트 인자가 필요합니다. dotnet run --project server/검증/submission_storage/SubmissionChecks.csproj -- <프로젝트 루트>");
    return 2;
}
string workspace = Path.GetFullPath(args[0]);
string testRoot = Path.Combine(workspace, "server", "build", "tests", "storage-fixture-" + Guid.NewGuid().ToString("N"));
Directory.CreateDirectory(testRoot);
int checks = 0;
void Check(bool condition, string name) { if (!condition) throw new Exception(name); checks++; }
var db = new FakeRepository();
var config = new ConfigurationBuilder().AddInMemoryCollection(new Dictionary<string,string?>
{ ["InspectionStorage:Enabled"] = "true", ["InspectionImages:RootPath"] = testRoot }).Build();
var environment = new TestEnvironment { ContentRootPath = workspace };
var files = new InspectionImageStorageService(config, environment);
var service = new InspectionSubmissionSaveService(config, db, files, NullLogger<InspectionSubmissionSaveService>.Instance);
var validator = new InspectionSubmissionService(new InspectionBundleService());
ValidatedSubmission Make(string inspection, string request, byte marker=1, int work=1)
{
    var bytes = new byte[] { 1,2,3,marker }; // 여기서는 디스크 보관/복구만 검증. PNG 수신 검증은 HTTP 시험 담당.
    var meta = new InspectionSubmissionRequest { ContractVersion="inspection-upload-v1", WorkOrderId=work, TopModelVersion="model-v1",
        Bundle = new InspectionBundleRequest { SchemaVersion=2, InspectionId=inspection, RequestId=request, ComponentType="CAMERA_MODULE",
            Cameras = [new CameraInspectionRequest { Position="TOP",Status="PASS",CriteriaVersion="v1",InspectedAt="2026-10-21T01:00:00Z", Defects=[] },
                new CameraInspectionRequest { Position="LEFT",Status="NOT_REQUIRED",Defects=[] },
                new CameraInspectionRequest { Position="RIGHT",Status="NOT_REQUIRED",Defects=[] }] } };
    var images = new Dictionary<string, byte[]> { ["TOP"] = bytes };
    var hashes = new Dictionary<string,string> { ["TOP"] = Convert.ToHexString(SHA256.HashData(bytes)).ToLowerInvariant() };
    return new(meta, images, hashes, validator.Fingerprint(meta,hashes), "PASS");
}
async Task ExpectError(ValidatedSubmission s, int status, string code)
{
    try { await service.SaveAsync(s, default); throw new Exception("오류 기대"); }
    catch(SubmissionSaveException e) { Check(e.HttpStatus == status && e.Code == code, code); }
}
try
{
    var sample = Make(new string('a',32),new string('b',32));
    config["InspectionStorage:Enabled"]="false";
    await ExpectError(sample,503,"STORAGE_DISABLED");
    Check(db.OpenCount==0,"비활성 DB 무접근");
    config["InspectionStorage:Enabled"]="true";
    var saved = await service.SaveAsync(sample, default);
    Check(saved.Code=="SAVED" && saved.Saved && db.Rows.Count==1,"신규 저장");
    string image = Path.Combine(testRoot,sample.Metadata.Bundle!.InspectionId!,sample.PayloadHash,"TOP.png");
    Check(File.ReadAllBytes(image).SequenceEqual(sample.Images["TOP"]),"파일 내용");
    var again=await service.SaveAsync(sample,default);
    Check(again.Code=="ALREADY_SAVED" && again.PassageId==saved.PassageId && db.Rows.Count==1,"재전송 중복 방지");
    // 새 정책으로 수신 검증 결과가 달라져도 이미 저장된 판정·회차를 보존한다.
    var policyChanged=await service.SaveAsync(sample with { FinalJudgment="DEFECT" },default);
    Check(policyChanged.FinalJudgment=="PASS" && policyChanged.PassageId==saved.PassageId,"재전송 응답은 DB 기존 판정 유지");
    await ExpectError(Make(new string('a',32),new string('c',32)),409,"SUBMISSION_CONFLICT");
    await ExpectError(Make(new string('d',32),new string('b',32)),409,"SUBMISSION_CONFLICT");
    await ExpectError(Make(new string('a',32),new string('b',32),2),409,"SUBMISSION_CONFLICT");
    var closed=Make(new string('e',32),new string('f',32),work:2);
    await ExpectError(closed,422,"WORK_ORDER_NOT_RUNNING");
    Check(!Directory.Exists(Path.Combine(testRoot,closed.Metadata.Bundle!.InspectionId!)),"실패 작업에 파일 없음");
    File.Delete(image);
    await service.SaveAsync(sample,default);
    Check(File.Exists(image),"DB 성공 후 누락 파일 복구");
    await File.WriteAllBytesAsync(image,[9,9,9,9]);
    await ExpectError(sample,503,"IMAGE_STORAGE_CONFLICT");
    Check(File.ReadAllBytes(image).SequenceEqual(new byte[]{9,9,9,9}),"기존 변조 파일 덮어쓰기 금지");
    await File.WriteAllBytesAsync(image,sample.Images["TOP"]);
    var pending=Make(new string('1',32),new string('2',32));
    db.FailCommit=true;
    await ExpectError(pending,503,"IMAGE_STORAGE_UNAVAILABLE");
    Check(db.Rows.Count==1,"commit 실패 시 DB 미반영");
    db.FailCommit=false;
    Check((await service.SaveAsync(pending,default)).Code=="SAVED" && db.Rows.Count==2,"잔여 파일 요청 재시도");
    var parallel=Make(new string('3',32),new string('4',32));
    var results=await Task.WhenAll(Enumerable.Range(0,5).Select(_=>service.SaveAsync(parallel,default)));
    Check(results.Count(r=>r.Code=="SAVED")==1 && results.Count(r=>r.Code=="ALREADY_SAVED")==4 && db.Rows.Count==3,"동시 동일 요청");
    // UNKNOWN은 TOP HOLD만 허용하고 사진/영속 ID 재전송 규칙을 그대로 적용한다.
    var unknownMeta=new InspectionSubmissionRequest { ContractVersion="inspection-upload-v1",WorkOrderId=1,TopModelVersion="model-v1",
        Bundle=new InspectionBundleRequest {SchemaVersion=2,InspectionId=new string('7',32),RequestId=new string('8',32),ComponentType="UNKNOWN",
            Cameras=[new CameraInspectionRequest {Position="TOP",Status="HOLD",CriteriaVersion="v1",InspectedAt="2026-10-24T01:00:00Z",Reason="Product not recognized",Defects=[]},
                new CameraInspectionRequest {Position="LEFT",Status="NOT_REQUIRED",Defects=[]},new CameraInspectionRequest {Position="RIGHT",Status="NOT_REQUIRED",Defects=[]}] } };
    Check(validator.ValidateMetadata(unknownMeta).Count==0,"UNKNOWN TOP HOLD 검증");
    var unknown=new ValidatedSubmission(unknownMeta,sample.Images,sample.ImageHashes,validator.Fingerprint(unknownMeta,sample.ImageHashes),"HOLD");
    var unknownSaved=await service.SaveAsync(unknown,default);
    Check(unknownSaved.Code=="SAVED" && unknownSaved.FinalJudgment=="HOLD","UNKNOWN 보류 저장");
    Check((await service.SaveAsync(unknown,default)).PassageId==unknownSaved.PassageId,"UNKNOWN 재전송 같은 회차");
    config["InspectionImages:RootPath"]="";
    await ExpectError(sample,503,"IMAGE_STORAGE_NOT_CONFIGURED");
    Console.WriteLine($"결과 저장 Service 검증: {checks}건 통과 (DB 대체 세션·실제 임시 파일, 실제 MySQL 미사용)");
}
finally
{
    string allowed=Path.Combine(workspace,"server","build","tests")+Path.DirectorySeparatorChar;
    if(!Path.GetFullPath(testRoot).StartsWith(allowed,StringComparison.OrdinalIgnoreCase)) throw new Exception("시험 정리 경로 범위");
    Directory.Delete(testRoot,true);
}
return 0;

sealed class FakeRepository : IInspectionSubmissionRepository
{
    public List<ExistingSubmission> Rows { get; }=[];
    public int OpenCount;
    public bool FailCommit;
    private readonly SemaphoreSlim gate=new(1,1);
    public async Task<IInspectionSubmissionSession> OpenAsync(CancellationToken ct)
    { await gate.WaitAsync(ct); OpenCount++; return new Session(this,gate); }
    private sealed class Session(FakeRepository db,SemaphoreSlim gate):IInspectionSubmissionSession
    {
        private ExistingSubmission? pending;
        public Task<IReadOnlyList<ExistingSubmission>> FindAsync(string inspection,string request,CancellationToken ct)
            =>Task.FromResult<IReadOnlyList<ExistingSubmission>>(db.Rows.Where(x=>x.InspectionId==inspection||x.RequestId==request).ToArray());
        public Task<bool> IsWorkOrderRunningAsync(int id,CancellationToken ct)=>Task.FromResult(id==1);
        public Task<int> InsertAsync(ValidatedSubmission s,IReadOnlyDictionary<string,string> paths,CancellationToken ct)
        { int id=db.Rows.Count+1;pending=new(id,s.Metadata.Bundle!.InspectionId!,s.Metadata.Bundle.RequestId!,s.PayloadHash,s.FinalJudgment);return Task.FromResult(id); }
        public Task CommitAsync(CancellationToken ct)
        { if(db.FailCommit) throw new IOException("모의 commit 실패");db.Rows.Add(pending!);return Task.CompletedTask; }
        public ValueTask DisposeAsync(){gate.Release();return ValueTask.CompletedTask;}
    }
}
sealed class TestEnvironment:IWebHostEnvironment
{
    public string ApplicationName {get;set;}="StorageChecks";
    public string EnvironmentName {get;set;}="Testing";
    public string ContentRootPath {get;set;}="";
    public IFileProvider ContentRootFileProvider {get;set;}=new NullFileProvider();
    public string WebRootPath {get;set;}="";
    public IFileProvider WebRootFileProvider {get;set;}=new NullFileProvider();
}
