// 제품 종류·채널·상태·불량 상세의 관계를 검사하고 제품 최종 판정을 모은다.
// 영상에서 불량을 검출하는 코드가 아니다. PC가 보낸 판정의 일관성을 확인한다.
using Manufacturing.Server.DTOs;
using System.Globalization;
using System.Text.RegularExpressions;

namespace Manufacturing.Server.Services;

// 카메라 결과의 관계를 검증한다. 촬영·영상 판독·저장·장치 제어는 하지 않는다.
public sealed class InspectionBundleService
{
    public List<string> Validate(InspectionBundleRequest request)
    {
        var errors = new List<string>();
        var cameras = request.Cameras!;
        if (cameras.Any(camera => camera is null))
        {
            errors.Add("카메라 결과에 null을 넣을 수 없습니다.");
            return errors;
        }

        var positions = cameras.Select(camera => camera!.Position).ToHashSet();
        if (positions.Count != 3 || !positions.SetEquals(["TOP", "LEFT", "RIGHT"]))
            errors.Add("TOP·LEFT·RIGHT를 각각 한 번씩 보내 주세요.");
        // 제품 미인식은 TOP HOLD + 촬영 이미지로 보존한다. 측면 검사를 실행했다고 꾸미지 않는다.
        if(request.ComponentType == "UNKNOWN" && cameras.FirstOrDefault(c => c!.Position == "TOP")?.Status != "HOLD")
            errors.Add("UNKNOWN 제품의 TOP 판정은 HOLD여야 합니다.");
        foreach (var item in cameras)
        {
            var camera = item!;
            var defects = camera.Defects!;
            bool required = request.ComponentType == "MCP3008" || camera.Position == "TOP";
            if (!required && camera.Status != "NOT_REQUIRED")
                errors.Add("카메라 모듈·미인식 제품의 측면 검사는 NOT_REQUIRED로 보내 주세요.");
            if (required && camera.Status == "NOT_REQUIRED")
                errors.Add($"{camera.Position}은 필수 검사이므로 생략할 수 없습니다.");
            if (camera.Status is "PASS" or "DEFECT" or "HOLD" && string.IsNullOrWhiteSpace(camera.CriteriaVersion))
                errors.Add($"{camera.Position}의 검사 기준 버전이 필요합니다.");
            bool inspected = camera.Status is "PASS" or "DEFECT" or "HOLD";
            if (inspected && string.IsNullOrWhiteSpace(camera.InspectedAt))
                errors.Add($"{camera.Position}의 실제 검사 시각이 필요합니다.");
            if (camera.InspectedAt is not null && (!Regex.IsMatch(camera.InspectedAt, @"T.*(Z|[+-]\d{2}:\d{2})$") || !DateTimeOffset.TryParse(camera.InspectedAt, CultureInfo.InvariantCulture, DateTimeStyles.None, out _)))
                errors.Add($"{camera.Position}의 검사 시각에 Z 또는 시간대 오프셋을 넣어 주세요.");
            if (camera.Status is "PENDING" or "NOT_REQUIRED" && (camera.InspectedAt is not null || camera.ImagePath is not null || camera.CriteriaVersion is not null))
                errors.Add($"{camera.Position}의 미검사 상태에는 이전 검사 시각·사진·기준 버전을 넣지 않습니다.");
            if (camera.Status is "HOLD" or "ERROR" && string.IsNullOrWhiteSpace(camera.Reason))
                errors.Add($"{camera.Position}의 보류·오류 사유를 적어 주세요.");
            if (camera.Status == "DEFECT" && defects.Count == 0)
                errors.Add($"{camera.Position}의 불량 상세가 필요합니다.");
            if (camera.Status != "DEFECT" && defects.Count > 0)
                errors.Add($"{camera.Position}의 확정 불량 상세는 DEFECT 상태에서만 보냅니다.");
            if (defects.Any(defect => defect is null))
            {
                errors.Add($"{camera.Position} 불량 목록에 null을 넣을 수 없습니다.");
                continue;
            }

            var keys = new HashSet<(string?, int?)>();
            foreach (var defectItem in defects)
            {
                var defect = defectItem!;
                if (!keys.Add((defect.DefectType, defect.PinNumber)))
                    errors.Add($"{camera.Position}에 동일한 불량 상세가 중복되었습니다.");
                if (camera.Position == "TOP")
                {
                    var allowed = request.ComponentType == "MCP3008" ? "MCP_LABEL_MISSING" : "CAM_LENS_MISSING";
                    if (defect.DefectType != allowed || defect.PinNumber is not null)
                        errors.Add($"상단 불량은 {allowed}이며 핀 번호를 넣지 않습니다.");
                }
                else
                {
                    int first = camera.Position == "LEFT" ? 1 : 9;
                    if (defect.DefectType != "MCP_PIN_MISSING" || defect.PinNumber is null || defect.PinNumber < first || defect.PinNumber > first + 7)
                        errors.Add($"{camera.Position} 핀 누락 번호는 {first}~{first + 7}입니다.");
                }
            }
        }

        return errors;
    }

    // 검사 실행 상태와 품질 판정을 분리한다. MCU의 실제 공정 상태는 아니다.
    public string GetExecutionStatus(InspectionBundleRequest request)
    {
        var required = request.Cameras!.Where(camera => camera!.Status != "NOT_REQUIRED");
        if (required.Any(camera => camera!.Status == "ERROR"))
            return "FAULT";
        if (required.Any(camera => camera!.Status == "PENDING"))
            return "PENDING";
        return "COMPLETED";
    }

    // 실행 미완료·오류를 품질 판정으로 저장하지 않는다.
    public string? GetFinalJudgment(InspectionBundleRequest request)
    {
        var required = request.Cameras!.Where(camera => camera!.Status != "NOT_REQUIRED").ToList();
        if (GetExecutionStatus(request) != "COMPLETED")
            return null;
        // 필수 검사가 끝나면 확정 불량을 우선한다. 다른 채널의 HOLD는 원본 그대로 보존한다.
        // DEFECT → HOLD → PASS이며, 위의 실행 미완료·오류 차단과는 별개다.
        if (required.Any(camera => camera!.Status == "DEFECT"))
            return "DEFECT";
        if (required.Any(camera => camera!.Status == "HOLD"))
            return "HOLD";
        return "PASS";
    }
}
