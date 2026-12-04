# 2026-10-24 — 실행 비전의 현재 기준

실제 실행 소스는 vision/runtime이다. 기존 검사640×480·모델·임계값·핀 번호 규칙을 유지하면서1600×1200 원본에서4:3 TOP 확대/측면 핀 번호·초록/빨간 검출 표시 PNG를 만든다. 이 이미지가 MFC 표시와 API 저장에 함께 사용된다. UNKNOWN은 TOP 보류 사진으로 보존하고 품종을 추정하지 않는다. [2·3·4 결합·검증](../docs/COMBINED_234_RELEASE_20261024.md).

촬영/검출은 Windows 검사 PC에서 실행하며 Pi로 이전하는 것은 API·Flask·이미지 저장소다. 실제1600 수신·FPS·USB·화질은 아직 장비 확인이 필요하다. 아래 예전 미연결 설명은 당시 개발 이력이다.

# 비전 검사 개발 상태

업데이트: **2026-10-20 / 우지훈 / feature/opencv**

## 개발 진행상황 — 2026-10-20 / 우지훈

- 촬영과 검출의 역할을 정리했다. 촬영 이미지를 상단은 YOLO, 좌·우측은 OpenCV 핀 검사로 전달하는 방향이다.
- TOP 수동 촬영·원본 저장·함수 전달과 측면 좌1~8·우9~16 핀 검사는 기존 구현을 유지한다. 센서 기반 자동 촬영·MCU 공정 연결은 아직 미연결이다.
- 로컬에서 TOP 공통 결과 구조 `TopInspectionResult`(top-result-v1)를 준비하고, 새 헤더를 포함한 기존 TOP 검증 대상의 Release 빌드를 확인했다. 품종·실행 상태·상단 판정·불량 코드·검출 박스·표시 이미지·모델/기준 버전을 반환하는 구조다.
- 촬영 코드와 TOP YOLO의 비전 코드 병합은 홍석민 담당자가 진행하기로 했다. 병합용 소스 사본을 로컬에서 준비했으며 실제 YOLO 추론·결과 회수 연결은 아직 완료되지 않았다.
- 최종 흐름은 같은 제품의 TOP·측면 결과 취합 → HTTP JSON으로 API 전송 → 서버 검증·DB 저장 → MFC·Flask 조회다. 공통 제품 ID 연결·결과 취합·저장 전송은 후속 구현이다.
- MFC는 상단·좌측·우측의 검출 표시 이미지 3개를 함께 표시하는 방향이다. 보유 사진의 핀 박스 표시 시험은 진행 중이며 완료로 기록하지 않는다.

**이번 원격 변경은 README 진행상황만이다. 새 결과 헤더·전달 자료·개인 문서·시험 사진·소스 변경은 포함하지 않았다.** 아래 빌드 안내와 10월19일 검증은 기존 저장소 소스 기준이다.

| 폴더 | 구현 상태 |
| --- | --- |
| camera | C++ 상단 수동 촬영·저장·함수 전달. 실제 YOLO 추론 미연결 |
| side_opencv | C++ MCP3008 좌우 각각 8핀 누락 검사. 좌측 1~8·우측 9~16 표시 |
| top_yolo | 홍석민 담당. 이번 업로드에서 변경하지 않음 |

현장 사용자 시험에서 약간 틀어진 제품 검출 개선을 확인했지만 모든 각도·위치·조명 정확도를 보장하지 않는다. 측면은 바디·라벨 검사를 하지 않는다. 자동 촬영은 센서/정지 타이밍 확정 후 상단·측면을 함께 개발한다. 검사 프로그램 API 전송·MFC 직접 연동은 아직 없다.

## Windows 빌드·실행

Visual Studio 2022 C++ 도구·CMake와 OpenCV 4.13.0 SDK를 별도로 준비한다. SDK·DLL·모델·대량 사진은 Git 제외다. 저장소 루트에서 다음 명령을 사용한다.

```powershell
cmake -S vision -B build/vision -A x64 -DOpenCV_DIR="설치한SDK의/OpenCVConfig.cmake폴더"
cmake --build build/vision --config Release
cd vision/side_opencv
../../build/vision/Release/inspect_images.exe --check-runtime
../../build/vision/Release/inspect_images.exe --camera 1
```

--camera 1은 좌측 역할, --camera 2는 우측 역할, --top은 상단 수동 촬영이다. 실제 장치 번호는 side_opencv/camera_config.ini에서 변경한다. 현재 1/0/2는 예시이므로 다른 PC에서 화면을 확인한다. 작업 폴더는 vision/side_opencv다. OpenCV DLL은 CMake가 실행 파일 옆에 복사하고 MSVC 런타임도 필요하다.

사진 일괄 검사는 side_opencv/MCP3008_측면데이터/left 또는 right의 normal·pin_missing에 PNG를 준비해야 한다. 대량 표본은 업로드하지 않았다. 현장 카메라 검사는 별도 표본 없이 실행한다.

[촬영](camera/README.md) · [측면](side_opencv/README.md) · [통합 검토](../docs/팀장검토_통합방향_20261019.md)


## 공유 폴더 재배치 검증 — 2026-10-19

새 팀 구조로 재배치한 파일에서 C++ 검사 Release 빌드·실행 의존성 확인, 상단 전달25건(checks=25 errors=0), ASP.NET Core Release 빌드 경고0·오류0, HTTP96건을 다시 통과했다. USB 카메라·실제 DB·Pi·MFC 앱은 실행하지 않았다. SDK/패키지는 기존 로컬 설치·캐시를 사용했으며 신규 PC 다운로드부터의 검증은 아니다.
