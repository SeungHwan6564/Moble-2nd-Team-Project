// 작업 관리의 상태 충돌·설정·DB 오류를 전달한다. HTTP 변환은 Controller가 담당한다.
namespace Manufacturing.Server.Services;

public sealed class WorkOrderException(int httpStatus, string code, string message) : Exception(message)
{
    public int HttpStatus { get; } = httpStatus;
    public string Code { get; } = code;
}
