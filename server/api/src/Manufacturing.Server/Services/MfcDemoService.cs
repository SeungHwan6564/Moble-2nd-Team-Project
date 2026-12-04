// 화면 연결 시험 전용 자료와 BMP를 만든다. 실제 DB 결과 변환·저장·불량률 집계에는 사용하지 않는다.
// 시험 API 활성화 여부는 MfcController가 확인한다. 기존 DEMO 응답과 이미지 내용은 유지한다.
using Manufacturing.Server.DTOs;

namespace Manufacturing.Server.Services;

public sealed class MfcDemoService
{
    // MFC 화면 연결 시험용 고정 자료다. 실제 DB에 결과를 저장하거나 장비를 실행하지 않는다.
    public MfcInspectionResponse Demo(string scenario)
    {
        var cameras = new[]
        {
            "TOP",
            "LEFT",
            "RIGHT"
        }.Select(role =>
        {
            string status = scenario switch
            {
                "pending" when role != "TOP" => "PENDING",
                "error" when role == "LEFT" => "ERROR",
                "hold" when role == "LEFT" => "HOLD",
                "defect" when role == "LEFT" => "DEFECT",
                "module" when role != "TOP" => "NOT_REQUIRED",
                _ => "PASS"
            };
            return new MfcCameraResponse(
                role,
                status,
                status == "DEFECT" ? [3, 6] : [],
                status == "DEFECT" ? ["MCP_PIN_MISSING"] : [],
                status is "PENDING" or "NOT_REQUIRED" or "ERROR" ? null : $"/api/v1/mfc/demo/images/{role}",
                status is "PENDING" or "NOT_REQUIRED" or "ERROR" ? null : DateTimeOffset.Parse("2026-10-19T00:00:00Z"),
                status is "ERROR" or "HOLD" ? "화면 확인용 시험 상태입니다." : null
            );
        }).ToArray();
        return new(
            "DEMO",
            $"demo:{scenario}",
            null,
            scenario == "module" ? "CAMERA_MODULE" : "MCP3008",
            scenario == "error" ? "FAULT" : scenario == "pending" ? "PENDING" : "COMPLETED",
            scenario is "error" or "pending" ? null : scenario == "defect" ? "DEFECT" : scenario == "hold" ? "HOLD" : "PASS",
            cameras
        );
    }

    // 보유 사진을 화면에 표시하는 시험이다. 추론/DB 결과로 취급하지 않는다.
    public MfcInspectionResponse PhotoPreview(IReadOnlyDictionary<string, string> photoUrls)
    {
        var cameras = new[]
        {
            "TOP",
            "LEFT",
            "RIGHT"
        }.Select(role =>
        {
            bool available = photoUrls.TryGetValue(role, out var url);
            return new MfcCameraResponse(role, available ? "HOLD" : "PENDING", [], [], available ? url : null, null, available ? "보유 사진 표시 시험 · 자동 검사 미실행" : "해당 채널 시험 사진 미준비");
        }).ToArray();
        bool incomplete = cameras.Any(camera => camera.Status == "PENDING");
        return new("DEMO", "demo:photo-preview", null, "MCP3008", incomplete ? "PENDING" : "COMPLETED", incomplete ? null : "HOLD", cameras);
    }

    // 실제 검사 사진이 아닌 전송·화면 배치 확인용 BMP. 채널마다 색상과 막대 수가 다르다.
    public byte[] DemoImage(string role)
    {
        using var stream = new MemoryStream();
        using var writer = new BinaryWriter(stream);
        const int width = 320, height = 180, size = width * height * 3;
        writer.Write((ushort)0x4D42);
        writer.Write(54 + size);
        writer.Write(0);
        writer.Write(54);
        writer.Write(40);
        writer.Write(width);
        writer.Write(height);
        writer.Write((ushort)1);
        writer.Write((ushort)24);
        writer.Write(0);
        writer.Write(size);
        writer.Write(0);
        writer.Write(0);
        writer.Write(0);
        writer.Write(0);
        int count = role == "TOP" ? 1 : role == "LEFT" ? 2 : 3;
        for (int y = 0; y < height; y++)
            for (int x = 0; x < width; x++)
            {
                bool bar = y > 40 && y < 140 && x > 30 && x < 30 + count * 70 && (x - 30) % 70 < 45;
                writer.Write((byte)(bar && role == "RIGHT" ? 240 : 35));
                writer.Write((byte)(bar && role == "LEFT" ? 240 : 35));
                writer.Write((byte)(bar && role == "TOP" ? 240 : 35));
            }

        return stream.ToArray();
    }
}
