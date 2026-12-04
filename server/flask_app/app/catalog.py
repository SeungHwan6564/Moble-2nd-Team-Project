"""팀에서 전달받은 기준정보 초안. 관리 화면이 필요해지면 DB로 분리한다."""

COMPONENT_DEFECTS = {
    "MCP3008": {
        "LABEL_MISSING": "라벨 공급·부착 공정",
        "PIN_MISSING": "핀 가공·취급 공정",
    },
    "RASPBERRY_PI_CAMERA_MODULE": {
        "LENS_MISSING": "렌즈 조립 공정",
    },
}
INSPECTION_PLAN = {
    "classification": {"position": "TOP", "method": "YOLO", "task": "소자 종류 분류"},
    "defect_detection": {"positions": ["LEFT", "RIGHT"], "method": "OpenCV", "task": "누락 불량 검사"},
    "status": "PLANNED_NOT_CONNECTED",
}
JUDGMENTS = ("OK", "NG", "UNDECIDABLE")
POSITIONS = ("TOP", "LEFT", "RIGHT")
