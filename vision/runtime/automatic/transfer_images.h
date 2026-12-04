#pragma once
#include "../camera_capture/top_inspection_result.h"

// 기존 검출 좌표계는 640x480이다. 원본·판정과 표시용 이미지를 분리한다.
cv::Mat inspection_frame(const cv::Mat& high_resolution_source);
cv::Mat top_transfer_image(const cv::Mat& source,const TopInspectionResult&);
cv::Mat side_transfer_image(const cv::Mat& source,const LiveInspection&);
// 전송과 MFC가 같은 이미지를 사용하도록 이 단계에서 5MiB PNG 상한도 확인한다.
cv::Mat bounded_transfer_image(const cv::Mat& image);
