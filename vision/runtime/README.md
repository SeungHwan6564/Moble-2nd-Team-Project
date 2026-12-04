# MFC 연결용 비전 런타임 부분집합

출처는 feature/yolo 46fd5950256342554a413726f8d44ff1d4965cd7이다. 기존 CameraFrames, YOLO 메모리 검사, SIDE 검사·이미지 도구, 제출/HTTP/outbox의 필요한 소스·공통 헤더19개만 포함한다. 원래 독립 자동 운전 프로그램·별도 Serial 소유자·공정 제어 구현은 연결하지 않는다.

빌드 시작점은 integration/pc/CMakeLists.txt이며 이 폴더에 별도 CMake 실행기를 만들지 않는다. 파일별 출처/해시는 integration/pc/SOURCES.json, 변경과 제한은 docs/MFC_INTEGRATION_FIX_20261022.md를 확인한다. 기존 TOP 학습/내보내기 파일은 유지하며 추론 모델은 integration/pc/assets에 별도로 고정했다.
