// DB 상대 경로나 시험 사진 설정을 실제 제공 가능한 서버 파일 경로로 해석한다.
// 지정 폴더 밖의 파일이나 링크를 따라가지 않으며 업로드 파일 쓰기는 별도 Service가 담당한다.
namespace Manufacturing.Server.Services;

public sealed class InspectionImageService(IConfiguration configuration, IWebHostEnvironment environment)
{
    public string? Resolve(string? storedPath) => ResolveInRoot(configuration["InspectionImages:RootPath"], storedPath);
    public string? ResolveDemoPhoto(string role)
    {
        if (role is not ("TOP" or "LEFT" or "RIGHT"))
            return null;
        return ResolveInRoot(configuration["MfcDemo:PhotoRootPath"], configuration[$"MfcDemo:PhotoFiles:{role}"]);
    }

    private string? ResolveInRoot(string? configured, string? storedPath)
    {
        if (string.IsNullOrWhiteSpace(configured) || string.IsNullOrWhiteSpace(storedPath))
            return null;
        try
        {
            string root = Path.GetFullPath(configured, environment.ContentRootPath);
            // DB에는 이미지 루트 기준 상대 경로만 허용한다. PC 절대 경로는 Pi에서 제공하지 않는다.
            if (Path.IsPathRooted(storedPath) || storedPath.Contains(':') || storedPath.Contains('\\'))
                return null;
            var parts = storedPath.Split('/');
            if (parts.Any(p => p is "" or "." or ".."))
                return null;
            string current = root;
            if (!Directory.Exists(root) || (File.GetAttributes(root) & FileAttributes.ReparsePoint) != 0)
                return null;
            foreach (string part in parts)
            {
                current = Path.Combine(current, part);
                if (!Path.Exists(current) || (File.GetAttributes(current) & FileAttributes.ReparsePoint) != 0)
                    return null;
            }

            return File.Exists(current) && ContentType(current) is not null ? current : null;
        }
        catch (Exception error) when (error is IOException or UnauthorizedAccessException or ArgumentException)
        {
            return null;
        }
    }

    public static string? ContentType(string path) => Path.GetExtension(path).ToLowerInvariant() switch
    {
        ".jpg" or ".jpeg" => "image/jpeg",
        ".png" => "image/png",
        ".bmp" => "image/bmp",
        _ => null
    };
}
