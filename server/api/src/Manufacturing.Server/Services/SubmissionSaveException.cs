// 검사 저장 중 예상 가능한 실패를 HTTP 상태·코드·안내 메시지로 전달한다. Controller가 응답으로 변환한다.
namespace Manufacturing.Server.Services;

public sealed class SubmissionSaveException(int httpStatus, string code, string message) : Exception(message)
{
    public int HttpStatus { get; } = httpStatus;
    public string Code { get; } = code;
}
