#include "pch.h"
#include "Communication/CInspectionReader.h"
#include "Communication/CApiClient.h"
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <thread>

namespace {
int checks = 0;
void Check(bool ok, const char* reason) {
    if (!ok) throw std::runtime_error(reason);
    ++checks;
}
void Mode(const CString& base, const wchar_t* name) {
    CApiClient control; control.SetBaseUrl(base);
    Check(control.Get(CString(L"/fixture/mode/") + name).success, "fixture mode failed");
}
ApiReadEvent Read(const CString& base, std::int64_t id, ApiReadEvent::Kind expected) {
    CInspectionReader reader;
    const auto generation = id ? reader.Start(base, id) : reader.Start(base);
    const auto deadline = GetTickCount64() + 5000;
    while (GetTickCount64() < deadline) {
        ApiReadEvent event;
        while (reader.TryPop(event)) {
            Check(event.generation == generation, "old generation event escaped");
            if (event.kind == ApiReadEvent::Kind::Health || event.kind == ApiReadEvent::Kind::Inspection) {
                Check(event.success, "healthy fixture failed");
                continue;
            }
            Check(event.kind == expected, "wrong terminal reader event");
            reader.Stop();
            return event;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    throw std::runtime_error("reader timed out");
}
}

int wmain(int argc, wchar_t** argv) {
    try {
        if (argc != 2 || CString(argv[1]).Left(17) != L"http://127.0.0.1:")
            throw std::runtime_error("isolated loopback fixture required");
        const CString base(argv[1]);
        Mode(base, L"normal");
        auto latest = Read(base, 0, ApiReadEvent::Kind::Images);
        Check(latest.inspection && latest.inspection->passageId == 11, "latest query changed");
        Check(latest.inspection->cameras[0].imageBytes && !latest.inspection->cameras[0].imageBytes->empty(), "latest image missing");
        auto earlier = Read(base, 7, ApiReadEvent::Kind::Images);
        Check(earlier.inspection && earlier.inspection->passageId == 7, "explicit ID returned latest");
        Check(earlier.inspection->cameras[0].imageBytes != nullptr, "explicit image missing");
        auto mismatch = Read(base, 8, ApiReadEvent::Kind::Failure);
        Check(!mismatch.success && !mismatch.inspection && mismatch.error.Find(L"회차") >= 0 && mismatch.error.Find(L"응답") >= 0, "mismatch not rejected before publication");
        auto missing = Read(base, 9, ApiReadEvent::Kind::NoInspection);
        Check(missing.httpStatus == 404 && !missing.inspection, "missing passage reported empty without another passage");
        Mode(base, L"empty");
        Check(Read(base, 0, ApiReadEvent::Kind::NoInspection).httpStatus == 404, "latest empty contract changed");
        const auto explicitEmpty=Read(base, 7, ApiReadEvent::Kind::NoInspection);
        Check(explicitEmpty.httpStatus == 404 && !explicitEmpty.inspection, "explicit empty is not a latest-query fallback");
        Mode(base, L"bad404");
        Check(Read(base, 0, ApiReadEvent::Kind::Failure).httpStatus == 404, "unrelated 404 treated as empty");
        Mode(base, L"unavailable");
        Check(Read(base, 0, ApiReadEvent::Kind::Failure).httpStatus == 503, "503 not preserved");
        Mode(base, L"demo");
        Check(!Read(base, 0, ApiReadEvent::Kind::Failure).success, "DEMO entered actual DB reader");
        Mode(base, L"malformed");
        Check(!Read(base, 0, ApiReadEvent::Kind::Failure).success, "bad schema accepted");
        Mode(base, L"image404");
        Check(Read(base, 7, ApiReadEvent::Kind::Images).inspection->cameras[0].imageState == L"MISSING", "missing image behavior changed");
        Mode(base, L"normal");
        CInspectionReader reader;
        for (const auto id : {0LL, -1LL}) {
            const auto rejectedGeneration=reader.Start(base,id);
            ApiReadEvent rejected;
            Check(reader.TryPop(rejected)&&rejected.generation==rejectedGeneration&&
                !rejected.success&&!rejected.inspection&&!rejected.error.IsEmpty(), "nonpositive explicit ID rejected synchronously without HTTP");
        }
        const auto first = reader.Start(base, 12);
        std::this_thread::sleep_for(std::chrono::milliseconds(60));
        const auto current = reader.Start(base, 7);
        Check(current > first, "generation not advanced");
        bool found = false;
        const auto deadline = GetTickCount64() + 5000;
        while (!found && GetTickCount64() < deadline) {
            ApiReadEvent event;
            while (reader.TryPop(event)) {
                Check(event.generation == current, "replaced query emitted old event");
                if (event.inspection) Check(event.inspection->passageId == 7, "replaced query showed old record");
                found |= event.kind == ApiReadEvent::Kind::Images;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        Check(found, "replacement query failed");
        reader.Stop();
        reader.Start(base, 12);
        std::this_thread::sleep_for(std::chrono::milliseconds(60));
        reader.Stop();
        std::this_thread::sleep_for(std::chrono::milliseconds(400));
        ApiReadEvent stopped;
        Check(!reader.TryPop(stopped), "stopped query emitted late result");
        std::cout << "PASS " << checks << " inspection reader assertions; loopback only\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FAIL after " << checks << ": " << e.what() << "\n";
        return 1;
    }
}
