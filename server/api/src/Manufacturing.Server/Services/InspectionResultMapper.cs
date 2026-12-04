// DB 검사 결과를 클라이언트 공통 응답으로 변환한다. MFC·Flask 이력·기간 통계가 같은 판정 규칙을 사용한다.
// 기존 MfcInspectionResponse와 image_url은 외부 API 계약이므로 이름·경로를 유지한다.
// 촬영·검출·DB 조회·시험 자료 생성은 담당하지 않는다.
using Manufacturing.Server.DTOs;

namespace Manufacturing.Server.Services;

public sealed class InspectionResultMapper
{
    // DB 조회 결과를 변환한다. 채널 누락·중복과 최종 판정 충돌도 확인해 표시용 상태에 반영한다.
    public MfcInspectionResponse FromDatabase(PassageResponse passage)
    {
        bool module = passage.ComponentType == "RASPBERRY_PI_CAMERA_MODULE";
        bool topOnly = module || passage.ComponentType == "UNKNOWN";
        var cameras = new[]
        {
            "TOP",
            "LEFT",
            "RIGHT"
        }.Select(role =>
        {
            var results = passage.Results.Where(r => r.Position == role).ToArray();
            if (results.Length == 0)
                return new MfcCameraResponse(role, topOnly && role != "TOP" ? "NOT_REQUIRED" : "PENDING", [], [], null, null, null);
            // 중복 항목은 임의 선택하지 않는다. 현재 계약은 카메라별 결과 1건이다.
            if (results.Length != 1)
                return new MfcCameraResponse(role, "HOLD", [], [], null, null, "같은 카메라의 결과가 여러 건입니다. 항목 통합 규칙을 확인해 주세요.");
            var r = results[0];
            var status = Judgment(r.Judgment) ?? "HOLD";
            return new MfcCameraResponse(role, status, r.Defects.Where(d => d.PinNumber.HasValue).Select(d => d.PinNumber!.Value).Distinct().Order().ToArray(), r.Defects.Select(d => d.DefectType switch
            {
                "PIN_MISSING" => "MCP_PIN_MISSING",
                "LABEL_MISSING" => "MCP_LABEL_MISSING",
                "LENS_MISSING" => "CAM_LENS_MISSING",
                _ => d.DefectType
            }).Distinct().Order().ToArray(), string.IsNullOrWhiteSpace(r.ImagePath) ? null : $"/api/v1/mfc/images/{r.ResultId}", r.InspectedAt, status == "HOLD" ? "판정 보류 또는 미지원 판정입니다." : null);
        }).ToArray();
        bool pending = cameras.Any(c => c.Status == "PENDING");
        // 저장된 최종 판정이 있어도 필요한 채널이 빠졌으면 완료로 표시하지 않는다.
        string? final = pending ? null : Judgment(passage.FinalJudgment);
        if (!pending && final is not null)
        {
            // 저장 시와 같은 DEFECT 우선 규칙을 적용하되 개별 채널의 HOLD는 바꾸지 않는다.
            string aggregate = cameras.Any(c => c.Status == "DEFECT") ? "DEFECT" : cameras.Any(c => c.Status == "HOLD") ? "HOLD" : "PASS";
            bool duplicate = passage.Results.GroupBy(r => r.Position).Any(group => group.Count() > 1);
            // DB 최종 판정과 상세가 충돌하면 양품으로 표시하지 않고 확인 대상으로 남긴다.
            // 중복 채널은 판정 보류와 다른 자료 오류이므로 DEFECT가 있어도 확인 대상으로 둔다.
            if (duplicate || aggregate != final)
                final = "HOLD";
        }

        return new(
            "DATABASE",
            $"passage:{passage.PassageId}",
            passage.PassageId,
            module ? "CAMERA_MODULE" : passage.ComponentType,
            pending || final is null ? "PENDING" : "COMPLETED",
            final,
            cameras
        );
    }

    private static string? Judgment(string? value) => value switch
    {
        "OK" => "PASS",
        "NG" => "DEFECT",
        "UNDECIDABLE" => "HOLD",
        _ => null
    };
}
