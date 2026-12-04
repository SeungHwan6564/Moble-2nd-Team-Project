# 실제 비전 소스의 이동 안내

현재 MFC가 사용하는 YOLO·OpenCV·카메라 코드는 [`vision/runtime/`](../../runtime/)으로 이동했다. 이 폴더에서는 소스를 수정하지 않는다.

- 실제 코드와 기존 README: [`vision/runtime/`](../../runtime/)
- 빌드 시작점: [`integration/pc/CMakeLists.txt`](../../../integration/pc/CMakeLists.txt)
- 파일별 원래 경로·출처·현재 해시: [`integration/pc/SOURCES.json`](../../../integration/pc/SOURCES.json)

2026-10-23 경로 정리이며, 이동한 소스의 내용과 기존 알고리즘은 유지했다.
