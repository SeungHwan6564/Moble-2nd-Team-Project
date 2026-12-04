"""웹 화면의 한국어 표시명. DB 코드는 기존 API와 동일하게 유지한다."""

COMPONENT_LABELS = {
    "MCP3008": "MCP3008",
    "UNKNOWN": "보류",
    "RASPBERRY_PI_CAMERA_MODULE": "카메라 모듈",
}
DEFECT_LABELS = {
    "PIN_MISSING": "핀 누락", "LABEL_MISSING": "라벨 누락", "LENS_MISSING": "렌즈 누락",
}
COMPONENT_COLORS = {"MCP3008": "#eb754f", "RASPBERRY_PI_CAMERA_MODULE": "#63a891"}
