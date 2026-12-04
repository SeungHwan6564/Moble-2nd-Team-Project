// 검사 저장 Service가 사용하는 DB 작업 계약이다. 실제 MySQL 구현과 시험용 구현을 교체할 수 있다.
// 세션 하나가 잠금·트랜잭션을 소유하며 조회 → 조건 확인 → 추가 → 커밋 순서로 사용한다.
using Manufacturing.Server.DTOs;

namespace Manufacturing.Server.Repositories;

// 실제 MySQL과 파일 저장의 조율 경계를 분리한다. 하나의 세션이 DB 잠금·트랜잭션을 소유한다.
public interface IInspectionSubmissionRepository
{
    Task<IInspectionSubmissionSession> OpenAsync(CancellationToken cancellationToken);
}

public interface IInspectionSubmissionSession : IAsyncDisposable
{
    Task<IReadOnlyList<ExistingSubmission>> FindAsync(string inspectionId, string requestId, CancellationToken cancellationToken);
    Task<bool> IsWorkOrderRunningAsync(int workOrderId, CancellationToken cancellationToken);
    Task<int> InsertAsync(ValidatedSubmission submission, IReadOnlyDictionary<string, string> imagePaths, CancellationToken cancellationToken);
    Task CommitAsync(CancellationToken cancellationToken);
}
