// 수신한 검출 PNG를 서버의 지정 폴더에 보관하고 DB용 상대 경로를 반환한다.
// 이미지 검출·박스 그리기는 PC 담당이며 이 클래스는 받은 파일의 보관만 담당한다.
using System.Security.Cryptography;
using Manufacturing.Server.DTOs;

namespace Manufacturing.Server.Services;

// 조회 경로 처리(InspectionImageService)와 업로드 이미지 보관 책임을 분리한다.
public sealed class InspectionImageStorageService(IConfiguration configuration, IWebHostEnvironment environment)
{
    public void CheckConfiguration()
    {
        if (string.IsNullOrWhiteSpace(configuration["InspectionImages:RootPath"]))
            throw new SubmissionSaveException(503, "IMAGE_STORAGE_NOT_CONFIGURED", "검사 이미지 보관 경로가 설정되지 않았습니다.");
    }

    public async Task<IReadOnlyDictionary<string, string>> EnsureAsync(ValidatedSubmission submission, CancellationToken cancellationToken)
    {
        CheckConfiguration();
        string root = Path.GetFullPath(configuration["InspectionImages:RootPath"]!, environment.ContentRootPath);
        CheckAncestors(root);
        // 요청 지문별 경로: 실패한 이전 요청의 파일을 다른 내용으로 덮어쓰지 않는다.
        string relativeDirectory = $"{submission.Metadata.Bundle!.InspectionId}/{submission.PayloadHash}";
        string folder = Path.Combine(root, relativeDirectory.Replace('/', Path.DirectorySeparatorChar));
        CheckAncestors(folder);
        Directory.CreateDirectory(folder);
        CheckAncestors(folder);
        var paths = new Dictionary<string, string>(StringComparer.Ordinal);
        foreach (var (role, bytes) in submission.Images)
        {
            if (role is not ("TOP" or "LEFT" or "RIGHT"))
                throw new InvalidOperationException("검증하지 않은 이미지 역할");
            string path = Path.Combine(folder, role + ".png");
            CheckAncestors(path);
            if (File.Exists(path))
            {
                if (new FileInfo(path).Length != bytes.LongLength)
                    throw FileConflict();
                byte[] old = await File.ReadAllBytesAsync(path, cancellationToken);
                if (!SHA256.HashData(old).AsSpan().SequenceEqual(SHA256.HashData(bytes)))
                    throw FileConflict();
            }
            else
            {
                // 완료되지 않은 파일이 조회되지 않도록 임시 파일에 모두 쓴 뒤 최종 이름으로 이동한다.
                string temporary = Path.Combine(folder, role + "." + Guid.NewGuid().ToString("N") + ".tmp");
                try
                {
                    await using (var file = new FileStream(temporary, FileMode.CreateNew, FileAccess.Write, FileShare.None, 65536, FileOptions.Asynchronous | FileOptions.WriteThrough))
                    {
                        await file.WriteAsync(bytes, cancellationToken);
                        await file.FlushAsync(cancellationToken);
                        file.Flush(flushToDisk: true);
                    }

                    File.Move(temporary, path); // 기존 파일을 덮어쓰지 않는다.
                }
                finally
                {
                    if (File.Exists(temporary))
                        File.Delete(temporary);
                }
            }

            paths.Add(role, relativeDirectory + "/" + role + ".png");
        }

        return paths;
    }

    private static SubmissionSaveException FileConflict() => new(503, "IMAGE_STORAGE_CONFLICT", "동일 요청 이미지 보관 상태를 확인해야 합니다. 원본 요청을 유지해 주세요.");
    // 상위 폴더까지 링크 여부를 확인해 설정한 저장 위치를 우회하는 경로를 거절한다.
    private static void CheckAncestors(string path)
    {
        for (string? current = path; current is not null; current = Path.GetDirectoryName(current))
            if (Path.Exists(current) && (File.GetAttributes(current) & FileAttributes.ReparsePoint) != 0)
                throw new SubmissionSaveException(503, "IMAGE_STORAGE_INVALID", "이미지 보관 경로에 링크를 사용할 수 없습니다.");
    }
}
