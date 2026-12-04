#include "pch.h"
#include "CInspectionParser.h"
#include <winrt/Windows.Data.Json.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <roapi.h>
#include <cmath>
#include <initializer_list>
#include <set>
#include <exception>
#include <utility>

#pragma comment(lib, "windowsapp.lib")

namespace
{
    using namespace winrt::Windows::Data::Json;

    // Workers use MTA. Tests or a caller already using STA keep their apartment.
    // Every successful RoInitialize, including S_FALSE, is balanced exactly once.
    struct JsonApartment
    {
        JsonApartment()
        {
            HRESULT hr = RoInitialize(RO_INIT_MULTITHREADED);
            if (hr == RPC_E_CHANGED_MODE) hr = RoInitialize(RO_INIT_SINGLETHREADED);
            winrt::check_hresult(hr);
        }
        ~JsonApartment() { RoUninitialize(); }
    };

    struct InvalidSchema { CString message; };

    void Require(bool condition, const CString& message)
    {
        if (!condition) throw InvalidSchema{ message };
    }

    IJsonValue Field(const JsonObject& object, const wchar_t* name)
    {
        Require(object.HasKey(name), CString(L"필수 JSON 필드 없음: ") + name);
        return object.Lookup(name);
    }

    CString StringValue(const IJsonValue& value, const wchar_t* name, bool nullable = false)
    {
        if (nullable && value.ValueType() == JsonValueType::Null) return {};
        Require(value.ValueType() == JsonValueType::String, CString(L"JSON 문자열 형식 오류: ") + name);
        const auto text = value.GetString();
        for (const auto ch : text)
            Require(ch != L'\0', CString(L"JSON 문자열에 NUL 포함: ") + name);
        return CString(text.c_str(), static_cast<int>(text.size()));
    }

    CString StringField(const JsonObject& object, const wchar_t* name, bool nullable = false)
    {
        return StringValue(Field(object, name), name, nullable);
    }

    JsonArray ArrayField(const JsonObject& object, const wchar_t* name)
    {
        const auto value = Field(object, name);
        Require(value.ValueType() == JsonValueType::Array, CString(L"JSON 배열 형식 오류: ") + name);
        return value.GetArray();
    }

    bool In(const CString& text, std::initializer_list<const wchar_t*> values)
    {
        for (const auto value : values) if (text == value) return true;
        return false;
    }

    int RoleIndex(const CString& role)
    {
        if (role == L"TOP") return 0;
        if (role == L"LEFT") return 1;
        if (role == L"RIGHT") return 2;
        return -1;
    }

    void ParseCamera(const JsonObject& object, ApiInspectionSnapshot& result, bool (&seen)[3])
    {
        const CString role = StringField(object, L"camera_role");
        const int index = RoleIndex(role);
        Require(index >= 0, L"알 수 없는 camera_role: " + role);
        Require(!seen[index], L"중복 camera_role: " + role);
        seen[index] = true;
        auto& camera = result.cameras[static_cast<size_t>(index)];
        camera.status = StringField(object, L"status");
        Require(In(camera.status, { L"PASS", L"DEFECT", L"HOLD", L"ERROR", L"PENDING", L"NOT_REQUIRED" }),
            L"알 수 없는 카메라 검사 상태: " + camera.status);
        camera.imageUrl = StringField(object, L"image_url", true);
        camera.inspectedAt = StringField(object, L"inspected_at", true);
        camera.reason = StringField(object, L"reason", true);

        const auto pins = ArrayField(object, L"missing_pin_numbers");
        std::set<int> uniquePins;
        for (const auto& value : pins)
        {
            Require(value.ValueType() == JsonValueType::Number, role + L" 누락 핀 번호는 정수여야 합니다.");
            const double pin = value.GetNumber();
            const int minimum = index == 1 ? 1 : 9;
            const int maximum = index == 1 ? 8 : 16;
            Require(index != 0 && std::isfinite(pin) && std::floor(pin) == pin && pin >= minimum && pin <= maximum,
                role + L" 누락 핀 물리 번호 범위 오류 (LEFT 1~8, RIGHT 9~16)");
            const auto number = static_cast<int>(pin);
            Require(uniquePins.insert(number).second, role + L" 누락 핀 번호 중복");
            camera.missingPins.push_back(number);
        }
        const auto codes = ArrayField(object, L"defect_codes");
        for (const auto& value : codes)
        {
            const CString code = StringValue(value, L"defect_codes[]");
            Require(!code.IsEmpty(), L"빈 불량 코드");
            camera.defectCodes.push_back(code); // Unknown codes remain visible rather than disappearing.
        }
        if (camera.status == L"PASS" || camera.status == L"PENDING" || camera.status == L"NOT_REQUIRED")
            Require(camera.missingPins.empty() && camera.defectCodes.empty(), role + L" 검사 상태와 불량 정보가 모순됩니다.");

        const bool unusedSide = (result.componentType == L"CAMERA_MODULE" || result.componentType == L"UNKNOWN") && index != 0;
        Require(unusedSide ? camera.status == L"NOT_REQUIRED" : camera.status != L"NOT_REQUIRED",
            role + L" 검사 구성과 NOT_REQUIRED 상태가 일치하지 않습니다.");

        // These states never retain another product's picture, even if a URL is supplied.
        if (camera.status == L"NOT_REQUIRED") camera.imageState = L"NOT_REQUIRED";
        else if (camera.status == L"PENDING") camera.imageState = L"WAITING";
        else if (camera.status == L"ERROR") camera.imageState = L"ERROR";
        else camera.imageState = camera.imageUrl.IsEmpty() ? L"NONE" : L"WAITING";
    }
}

bool ParseInspectionJson(const CString& json, ApiInspectionSnapshot& output, CString& error)
{
    error.Empty();
    try
    {
        JsonApartment apartment;
        JsonObject object{ nullptr };
        // Use a local uncached factory. The default static TryParse caches its COM
        // factory across calls, which is unsafe when this standalone helper owns
        // the caller's last apartment initialization and then tears it down.
        const auto factory = winrt::get_activation_factory<IJsonObjectStatics>(L"Windows.Data.Json.JsonObject");
        Require(factory.TryParse(winrt::hstring(json.GetString(), static_cast<uint32_t>(json.GetLength())), object),
            L"검사 응답이 올바른 JSON 객체가 아닙니다.");
        ApiInspectionSnapshot result;
        result.dataSource = StringField(object, L"data_source");
        Require(In(result.dataSource, { L"DEMO", L"DATABASE" }), L"data_source는 DEMO 또는 DATABASE여야 합니다.");
        result.inspectionId = StringField(object, L"inspection_id");
        Require(!result.inspectionId.IsEmpty(), L"검사 ID가 비어 있습니다.");
        const auto passage = Field(object, L"passage_id");
        if (passage.ValueType() != JsonValueType::Null)
        {
            Require(passage.ValueType() == JsonValueType::Number, L"passage_id는 양의 정수 또는 null이어야 합니다.");
            const double number = passage.GetNumber();
            // Windows.Data.Json exposes numbers as double. Refuse IDs that could be rounded.
            Require(std::isfinite(number) && number > 0 && number <= 9007199254740991.0 && std::floor(number) == number,
                L"passage_id가 정확히 표현 가능한 양의 정수가 아닙니다.");
            result.passageId = static_cast<std::int64_t>(number);
        }
        result.componentType = StringField(object, L"component_type");
        Require(In(result.componentType, { L"MCP3008", L"CAMERA_MODULE", L"UNKNOWN" }), L"알 수 없는 제품 종류");
        result.executionStatus = StringField(object, L"execution_status");
        Require(In(result.executionStatus, { L"COMPLETED", L"PENDING", L"FAULT" }), L"알 수 없는 검사 실행 상태");
        const auto finalValue = Field(object, L"final_judgment");
        result.finalJudgment = StringValue(finalValue, L"final_judgment", true);
        Require(finalValue.ValueType() == JsonValueType::Null || In(result.finalJudgment, { L"PASS", L"DEFECT", L"HOLD" }),
            L"알 수 없는 최종 판정");
        const auto cameras = ArrayField(object, L"cameras");
        Require(cameras.Size() == 3, L"TOP / LEFT / RIGHT 검사 항목 3개가 필요합니다.");
        bool seen[3] = {};
        for (const auto& value : cameras)
        {
            Require(value.ValueType() == JsonValueType::Object, L"cameras[] 항목은 객체여야 합니다.");
            ParseCamera(value.GetObject(), result, seen);
        }

        if (!result.finalJudgment.IsEmpty())
        {
            Require(result.executionStatus == L"COMPLETED", L"검사 실행 완료 전 최종 판정이 포함되었습니다.");
            for (const auto& camera : result.cameras)
            {
                Require(camera.status != L"PENDING" && camera.status != L"ERROR", L"미완료 / 오류 검사에 최종 판정이 포함되었습니다.");
                if (result.finalJudgment == L"PASS")
                    Require(camera.status == L"PASS" || camera.status == L"NOT_REQUIRED", L"정상 판정과 카메라별 검사 결과가 모순됩니다.");
            }
        }
        output = std::move(result);
        return true;
    }
    catch (const InvalidSchema& failure) { error = L"검사 응답 오류: " + failure.message; }
    catch (const winrt::hresult_error& failure)
    {
        error = L"JSON 해석 실패: ";
        error += failure.message().c_str();
    }
    catch (const std::exception&) { error = L"검사 응답 처리 중 메모리 또는 형식 오류"; }
    catch (...) { error = L"검사 응답을 해석할 수 없습니다."; }
    return false;
}

CString ApiJudgmentLabel(const ApiInspectionSnapshot& inspection)
{
    if (inspection.executionStatus == L"FAULT") return L"검사 오류";
    for (const auto& camera : inspection.cameras)
        if (camera.status == L"ERROR") return L"검사 오류";
    if (inspection.executionStatus == L"PENDING") return L"검사 중";
    if (inspection.finalJudgment == L"PASS") return L"정상";
    if (inspection.finalJudgment == L"DEFECT") return L"불량";
    if (inspection.finalJudgment == L"HOLD") return L"보류";
    return L"판정 미확정";
}

CString ApiCameraStatusLabel(const CString& status)
{
    if (status == L"PASS") return L"정상";
    if (status == L"DEFECT") return L"불량";
    if (status == L"HOLD") return L"보류";
    if (status == L"ERROR") return L"검사 오류";
    if (status == L"PENDING") return L"검사 대기";
    if (status == L"NOT_REQUIRED") return L"해당 없음 (N/A)";
    return L"상태 확인 불가";
}

CString ApiDefectLabel(const CString& code)
{
    if (code == L"MCP_PIN_MISSING") return L"MCP3008 핀 누락";
    if (code == L"MCP_LABEL_MISSING") return L"MCP3008 라벨 누락";
    if (code == L"CAM_LENS_MISSING") return L"카메라 렌즈 누락";
    return code.IsEmpty() ? CString(L"—") : code;
}

CString ApiServerErrorCode(const CString& json)
{
    try
    {
        if (json.IsEmpty() || json.GetLength() > 65536) return {};
        JsonApartment apartment;
        const auto factory = winrt::get_activation_factory<IJsonObjectStatics>(L"Windows.Data.Json.JsonObject");
        JsonObject object{ nullptr };
        if (!factory.TryParse(winrt::hstring(json.GetString(), static_cast<uint32_t>(json.GetLength())), object)) return {};
        const CString code = StringField(object, L"code");
        if (code.IsEmpty() || code.GetLength() > 64) return {};
        for (int i = 0; i < code.GetLength(); ++i)
            if (!(code[i] >= L'A' && code[i] <= L'Z') && !(code[i] >= L'0' && code[i] <= L'9') && code[i] != L'_') return {};
        return code;
    }
    catch (...) { return {}; }
}

CString ApiServerErrorLabel(const CString& json)
{
    try
    {
        if (json.IsEmpty() || json.GetLength() > 65536) return {};
        JsonApartment apartment;
        const auto factory = winrt::get_activation_factory<IJsonObjectStatics>(L"Windows.Data.Json.JsonObject");
        JsonObject object{ nullptr };
        if (!factory.TryParse(winrt::hstring(json.GetString(), static_cast<uint32_t>(json.GetLength())), object)) return {};
        const auto publicText = [](CString value) -> CString
        {
            // Details/trace/exception properties are never read. Keep only the
            // first public message line if a server mistakenly appends a trace.
            const int line = value.FindOneOf(L"\r\n");
            if (line >= 0) value = value.Left(line);
            if (value.FindOneOf(L"<>") >= 0) return {};
            for (int i = 0; i < value.GetLength(); ++i)
            {
                if (value[i] == L'\t') value.SetAt(i, L' ');
                else if (value[i] < L' ' || value[i] == 0x7f) return {};
            }
            value.Trim();
            while (value.Replace(L"  ", L" ") > 0) {}
            return value;
        };
        const CString code = object.HasKey(L"code") ? publicText(StringField(object, L"code", true)) : CString();
        const CString message = object.HasKey(L"message") ? publicText(StringField(object, L"message", true)) : CString();
        CString label = code;
        if (!message.IsEmpty()) label += (label.IsEmpty() ? CString() : CString(L" · ")) + message;
        if (label.GetLength() > 300)
        {
            int length = 299;
            if (IS_HIGH_SURROGATE(label[length - 1])) --length;
            label = label.Left(length) + L"…";
        }
        return label;
    }
    catch (...) { return {}; }
}
