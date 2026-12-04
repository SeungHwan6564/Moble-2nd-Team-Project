// 수신 검증을 마친 자료를 저장 단계에 전달하는 서버 내부 형식과 저장 응답이다.
// 이미지 바이트·파일별 해시·전체 요청 지문을 함께 보관해 동일 재전송 여부를 판단한다.
namespace Manufacturing.Server.DTOs;

// HTTP 파싱 완료 후 Service·Repository 사이에서 사용하는 서버 내부 값이다.
public sealed record ValidatedSubmission(
    InspectionSubmissionRequest Metadata,
    IReadOnlyDictionary<string, byte[]> Images,
    IReadOnlyDictionary<string, string> ImageHashes,
    string PayloadHash,
    string FinalJudgment
);
public sealed record SubmissionSaveResponse(string Code, bool Saved, string InspectionId, string RequestId, int PassageId, string FinalJudgment);
// 재전송 응답은 새 정책으로 재계산하지 않고 실제 저장된 최종 판정을 반환한다.
public sealed record ExistingSubmission(int PassageId, string InspectionId, string? RequestId, string PayloadHash, string FinalJudgment);
