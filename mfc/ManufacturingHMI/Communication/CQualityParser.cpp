#include "pch.h"
#include "CQualityParser.h"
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
    constexpr double ExactIntegerLimit = 9007199254740991.0;
    struct InvalidSchema { CString message; };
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
    void Require(bool condition, const CString& message)
    { if (!condition) throw InvalidSchema{ message }; }
    bool In(const CString& text, std::initializer_list<const wchar_t*> values)
    { for (const auto value : values) if (text == value) return true; return false; }
    IJsonValue Field(const JsonObject& object, const wchar_t* name)
    {
        Require(object.HasKey(name), CString(L"필수 JSON 필드 없음: ") + name);
        return object.Lookup(name);
    }
    CString String(const IJsonValue& value, const wchar_t* name, int maximum,
        bool nullable = false, bool lines = false)
    {
        if (nullable && value.ValueType() == JsonValueType::Null) return {};
        Require(value.ValueType() == JsonValueType::String, CString(L"문자열 형식 오류: ") + name);
        const auto raw = value.GetString();
        Require(raw.size() <= static_cast<unsigned>(maximum), CString(L"문자열 길이 초과: ") + name);
        for (const auto ch : raw)
            Require((ch >= L' ' || (lines && (ch == L'\r' || ch == L'\n'))) && ch != 0x7F,
                CString(L"제어 문자 포함: ") + name);
        return CString(raw.c_str(), static_cast<int>(raw.size()));
    }
    CString Text(const JsonObject& object, const wchar_t* name, int maximum, bool nullable = false)
    { return String(Field(object, name), name, maximum, nullable); }
    CString OptionalText(const JsonObject& object, const wchar_t* name, int maximum, bool lines = false)
    { return object.HasKey(name) ? String(object.Lookup(name), name, maximum, true, lines) : CString(); }
    JsonArray Items(const JsonObject& object)
    {
        const auto value = Field(object, L"items");
        Require(value.ValueType() == JsonValueType::Array, L"items는 배열이어야 합니다.");
        return value.GetArray();
    }
    JsonObject Object(const IJsonValue& value, const wchar_t* name)
    {
        Require(value.ValueType() == JsonValueType::Object, CString(name) + L"은 객체여야 합니다.");
        return value.GetObject();
    }
    JsonObject Root(const CString& json)
    {
        Require(json.GetLength() <= 1024 * 1024, L"JSON 크기 제한 초과");
        JsonObject object{ nullptr };
        const auto factory = winrt::get_activation_factory<IJsonObjectStatics>(L"Windows.Data.Json.JsonObject");
        Require(factory.TryParse(winrt::hstring(json.GetString(), static_cast<uint32_t>(json.GetLength())), object),
            L"올바른 JSON 객체가 아닙니다.");
        if (object.HasKey(L"data_source"))
            Require(Text(object, L"data_source", 32) == L"DATABASE", L"품질 알림은 DATABASE 응답만 표시합니다.");
        return object;
    }
    CString Id(const IJsonValue& value)
    {
        if (value.ValueType() == JsonValueType::Number)
        {
            const double number = value.GetNumber();
            Require(std::isfinite(number) && number > 0 && number <= ExactIntegerLimit && std::floor(number) == number,
                L"alert_id는 정확히 표현 가능한 양의 정수여야 합니다.");
            CString id; id.Format(L"%llu", static_cast<unsigned long long>(number)); return id;
        }
        const CString id = String(value, L"alert_id", 128);
        Require(!id.IsEmpty(), L"alert_id가 비어 있습니다.");
        for (int index = 0; index < id.GetLength(); ++index)
        {
            const auto ch = id[index];
            Require((ch >= L'0' && ch <= L'9') || (ch >= L'A' && ch <= L'Z') ||
                (ch >= L'a' && ch <= L'z') || ch == L'-' || ch == L'_', L"alert_id에 허용되지 않은 문자가 있습니다.");
        }
        return id;
    }
    unsigned NumberAt(const CString& value, int at, int count)
    {
        Require(at >= 0 && at + count <= value.GetLength(), L"시각 형식 오류");
        unsigned result = 0;
        for (int i = at; i < at + count; ++i)
        {
            Require(value[i] >= L'0' && value[i] <= L'9', L"시각 숫자 형식 오류");
            result = result * 10 + static_cast<unsigned>(value[i] - L'0');
        }
        return result;
    }
    CString KoreaTime(const CString& value)
    {
        Require(value.GetLength() >= 20 && value.GetLength() <= 40 && value[4] == L'-' && value[7] == L'-' &&
            value[10] == L'T' && value[13] == L':' && value[16] == L':', L"시간대가 있는 ISO8601 시각이 필요합니다.");
        SYSTEMTIME civil{};
        civil.wYear = static_cast<WORD>(NumberAt(value, 0, 4));
        civil.wMonth = static_cast<WORD>(NumberAt(value, 5, 2));
        civil.wDay = static_cast<WORD>(NumberAt(value, 8, 2));
        civil.wHour = static_cast<WORD>(NumberAt(value, 11, 2));
        civil.wMinute = static_cast<WORD>(NumberAt(value, 14, 2));
        civil.wSecond = static_cast<WORD>(NumberAt(value, 17, 2));
        Require(civil.wYear >= 1601 && civil.wYear <= 9998 && civil.wMonth >= 1 && civil.wMonth <= 12 &&
            civil.wDay >= 1 && civil.wDay <= 31 && civil.wHour <= 23 && civil.wMinute <= 59 && civil.wSecond <= 59,
            L"시각 범위 오류");
        int at = 19;
        if (value[at] == L'.')
        {
            const int fraction = ++at;
            while (at < value.GetLength() && value[at] >= L'0' && value[at] <= L'9') ++at;
            Require(at > fraction && at - fraction <= 9, L"소수 초 형식 오류");
        }
        int offsetMinutes = 0;
        if (at < value.GetLength() && value[at] == L'Z')
            Require(at + 1 == value.GetLength(), L"시각 시간대 형식 오류");
        else
        {
            Require(at + 6 == value.GetLength() && (value[at] == L'+' || value[at] == L'-') && value[at + 3] == L':',
                L"시각에 UTC 오프셋이 필요합니다.");
            const auto hours = NumberAt(value, at + 1, 2), minutes = NumberAt(value, at + 4, 2);
            Require(hours <= 14 && minutes < 60 && (hours != 14 || minutes == 0), L"UTC 오프셋 범위 오류");
            offsetMinutes = static_cast<int>(hours * 60 + minutes) * (value[at] == L'-' ? -1 : 1);
        }
        FILETIME file{};
        Require(SystemTimeToFileTime(&civil, &file) != FALSE, L"존재하지 않는 날짜입니다.");
        ULARGE_INTEGER stamp{}; stamp.LowPart = file.dwLowDateTime; stamp.HighPart = file.dwHighDateTime;
        const LONGLONG shifted = static_cast<LONGLONG>(stamp.QuadPart) +
            static_cast<LONGLONG>(540 - offsetMinutes) * 60 * 10000000;
        Require(shifted >= 0, L"한국 시간 변환 범위 오류");
        stamp.QuadPart = static_cast<ULONGLONG>(shifted);
        file.dwLowDateTime = stamp.LowPart; file.dwHighDateTime = stamp.HighPart;
        SYSTEMTIME korean{};
        Require(FileTimeToSystemTime(&file, &korean) != FALSE && korean.wYear <= 9999, L"한국 시간 변환 실패");
        CString result;
        result.Format(L"%04u-%02u-%02u %02u:%02u:%02u KST", korean.wYear, korean.wMonth, korean.wDay,
            korean.wHour, korean.wMinute, korean.wSecond);
        return result;
    }
    QualityLevel Level(const CString& severity, bool normal)
    {
        if (severity == L"WARNING") return QualityLevel::Caution;
        if (severity == L"INSPECTION_REQUEST") return QualityLevel::InspectionRequested;
        if (normal && severity == L"NORMAL") return QualityLevel::Normal;
        throw InvalidSchema{ L"알 수 없는 품질 수준: " + severity };
    }
    double Rate(const IJsonValue& value)
    {
        Require(value.ValueType() == JsonValueType::Number, L"불량률은 숫자여야 합니다.");
        const double number = value.GetNumber();
        Require(std::isfinite(number) && number >= 0 && number <= 100, L"불량률 범위 오류");
        return number;
    }
    bool Count(const JsonObject& object, const wchar_t* key, std::uint64_t& output)
    {
        if (!object.HasKey(key) || object.Lookup(key).ValueType() == JsonValueType::Null) return false;
        const auto value = object.Lookup(key);
        Require(value.ValueType() == JsonValueType::Number, CString(key) + L"는 정수여야 합니다.");
        const double number = value.GetNumber();
        Require(std::isfinite(number) && number >= 0 && number <= ExactIntegerLimit && std::floor(number) == number,
            CString(key) + L" 정수 범위 오류");
        output = static_cast<std::uint64_t>(number); return true;
    }
    template<class T> void Counts(const JsonObject& object, T& result)
    {
        const bool valid = Count(object, L"valid_count", result.validCount);
        const bool defect = Count(object, L"defect_count", result.defectCount);
        result.hasCounts = valid && defect;
        if (result.hasCounts) Require(result.defectCount <= result.validCount, L"불량 수량이 유효 수량보다 큽니다.");
    }
    template<class T, class Read> bool Parse(const CString& json, T& output, CString& error, Read read)
    {
        error.Empty();
        try
        {
            JsonApartment apartment;
            T result; read(Root(json), result); output = std::move(result); return true;
        }
        catch (const InvalidSchema& failure) { error = L"품질 응답 오류: " + failure.message; }
        catch (const winrt::hresult_error&) { error = L"품질 JSON 해석 실패"; }
        catch (const std::exception&) { error = L"품질 응답 처리 실패"; }
        catch (...) { error = L"품질 응답을 해석할 수 없습니다."; }
        return false;
    }
}

CString QualityDefectLabel(const CString& code)
{
    if (code == L"MCP_LABEL_MISSING") return L"라벨 누락";
    if (code == L"MCP_PIN_MISSING") return L"핀 누락";
    if (code == L"CAM_LENS_MISSING") return L"렌즈 누락";
    return code;
}
CString QualityComponentLabel(const CString& code)
{ return code == L"CAMERA_MODULE" ? CString(L"카메라 모듈") : code; }
CString QualitySeverityLabel(const CString& severity)
{
    if (severity == L"WARNING") return L"주의";
    if (severity == L"INSPECTION_REQUEST") return L"점검 요청";
    if (severity == L"NORMAL") return L"정상";
    return severity;
}

bool ParseQualityAlerts(const CString& json, QualityAlertList& output, CString& error)
{
    return Parse(json, output, error, [](const JsonObject& object, QualityAlertList& result) {
        const auto items = Items(object);
        Require(items.Size() <= 100, L"알림 조회 한도 100건 초과");
        std::set<CString> seen;
        for (const auto& value : items)
        {
            const auto item = Object(value, L"items[]"); QualityNotice notice;
            notice.id = Id(Field(item, L"alert_id"));
            Require(seen.insert(notice.id).second, L"중복 alert_id");
            notice.componentType = Text(item, L"component_type", 64);
            Require(!notice.componentType.IsEmpty(), L"품종이 비어 있습니다.");
            notice.code = Text(item, L"defect_type", 128);
            Require(!notice.code.IsEmpty(), L"불량 유형이 비어 있습니다.");
            notice.label = QualityDefectLabel(notice.code);
            notice.processName = Text(item, L"process_name", 256, true);
            if (notice.processName.IsEmpty()) notice.processName = L"미지정";
            notice.occurredAt = Text(item, L"occurred_at", 40);
            notice.occurredKst = KoreaTime(notice.occurredAt);
            notice.severity = Text(item, L"severity", 32); notice.level = Level(notice.severity, false);
            notice.status = Text(item, L"status", 32);
            Require(notice.status == L"OPEN", L"미확인 알림 조회에 OPEN 이외의 상태가 포함되었습니다.");
            notice.message = OptionalText(item, L"message", 2000, true);
            notice.checkGuide = OptionalText(item, L"check_guide", 4000, true);
            Counts(item, notice);
            if (item.HasKey(L"defect_rate_percent") && item.Lookup(L"defect_rate_percent").ValueType() != JsonValueType::Null)
            { notice.rate = Rate(item.Lookup(L"defect_rate_percent")); notice.hasRate = true; }
            result.items.push_back(std::move(notice));
        }
        result.atLimit = items.Size() == 100;
    });
}

bool ParseQualitySummary(const CString& json, QualitySummary& output, CString& error)
{
    // 실제 서버 items 계약을 읽는다. 최소 표본 미달은 0%가 아닌 수집 중이다.
    return Parse(json, output, error, [](const JsonObject& object, QualitySummary& result) {
        result.generatedAt = OptionalText(object, L"generated_at", 40);
        if (!result.generatedAt.IsEmpty()) KoreaTime(result.generatedAt);
        const auto items = Items(object); Require(items.Size() <= 100, L"품질 현황 항목 한도 초과");
        std::set<CString> seen;
        for (const auto& value : items)
        {
            const auto item = Object(value, L"items[]"); QualityCard card;
            card.componentType = Text(item, L"component_type", 64); card.code = Text(item, L"defect_type", 128);
            Require(!card.componentType.IsEmpty() && !card.code.IsEmpty(), L"품질 현황 품종/불량 유형 누락");
            Require(seen.insert(card.componentType + L"/" + card.code).second, L"중복 품질 현황 항목");
            card.label = QualityDefectLabel(card.code); Counts(item, card);
            const CString sample = Text(item, L"sample_status", 32);
            if (sample == L"COLLECTING" || sample == L"UNAVAILABLE")
            {
                Require(Field(item, L"defect_rate_percent").ValueType() == JsonValueType::Null &&
                    Field(item, L"severity").ValueType() == JsonValueType::Null, L"수집 중/확인 불가 비율과 수준은 null이어야 합니다.");
                card.level = sample == L"COLLECTING" ? QualityLevel::Collecting : QualityLevel::Unavailable;
            }
            else
            {
                Require(sample == L"READY", L"알 수 없는 표본 상태");
                card.rate = Rate(Field(item, L"defect_rate_percent")); card.hasRate = true;
                card.level = Level(Text(item, L"severity", 32), true);
            }
            result.cards.push_back(std::move(card));
        }
    });
}

bool ParseQualityAcknowledgement(const CString& json, const CString& expectedAlertId,
    QualityAckResponse& output, CString& error)
{
    return Parse(json, output, error, [&](const JsonObject& object, QualityAckResponse& result) {
        const auto saved = Field(object, L"saved");
        Require(saved.ValueType() == JsonValueType::Boolean, L"saved는 bool이어야 합니다.");
        result.saved = saved.GetBoolean();
        const auto alert = Object(Field(object, L"alert"), L"alert");
        result.alertId = Id(Field(alert, L"alert_id"));
        Require(!expectedAlertId.IsEmpty() && result.alertId == expectedAlertId, L"확인 요청과 응답 alert_id가 다릅니다.");
        result.status = Text(alert, L"status", 32);
        Require(In(result.status, { L"OPEN", L"ACKNOWLEDGED", L"RESOLVED" }), L"알 수 없는 확인 응답 알림 상태");
    });
}
