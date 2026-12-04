# GitHub 팀 협업 사용법

**2026-10-23 공통 기준 갱신:** 최종 통합본의 실제 수정 위치는 [SOURCE_LAYOUT](SOURCE_LAYOUT.md)를 따른다. main과 모든 원격 작업 브랜치를 같은 파일 구성으로 동기화하며 기존 담당자 커밋은 보존한다. 이후 자기 브랜치에서 최신 원격을 받은 뒤 개발한다. 아래 과거 담당 경로 표보다 새 실행 경로 표가 우선한다.

- 팀 저장소: [smlee11-hash/Moble-2nd-Team-Project](https://github.com/smlee11-hash/Moble-2nd-Team-Project), Private.
- 최신 운영 기준: 2026-10-19 사용자 확정. **팀원은 자기 브랜치에 커밋·푸시까지, 팀장 이성민은 브랜치 검토·PR 생성·main 병합을 담당한다.**
- 이전 안내의 "팀원이 PR을 만든다"는 절차를 이 문서로 대체한다. 기존 작업·커밋·브랜치는 보존한다.

## 1. 누가 어디까지 하는가

| 단계 | 팀원 | 팀장 이성민 |
| --- | --- | --- |
| 개발·검증 | 자기 feature에서 작업하고 실행/미검증을 기록 | 전체 구조·통합 기준 관리 |
| 공유 | 필요한 파일만 commit/push하고 브랜치·커밋·결과 보고 | 올라온 브랜치를 확인 |
| 검토·수정 | 요청받은 문제를 같은 브랜치에서 수정·재푸시 | 요구사항·계약·코드·시험 근거를 검토하고 수정 요청/재검토 |
| PR | 팀원에게 생성 의무 없음 | 병합 가능하다고 판단한 변경으로 직접 생성 |
| main 병합 | 직접 push·병합하지 않음 | PR 최종 diff 확인 후 merge commit으로 병합 |
| 다음 작업 | 최신 main을 같은 feature에 merge 후 계속 작업 | 병합 결과·통합 상태 관리 |

**자기 브랜치에 Push했다고 main에 반영되는 것은 아니다.** 팀장이 수정이 필요하다고 판단하면 같은 브랜치에서 수정·재푸시한 뒤 다시 검토한다. 큰 작업 전체를 기다리지 말고 검토 가능한 기능 단위로 공유한다.

## 2. 내 담당 브랜치

| 사람 | 자기 브랜치 | 기본 작업 위치 |
| --- | --- | --- |
| 이성민 | feature/arduino | arduino/, 전체 MCU·통합 |
| 양승희 | feature/mfc | mfc/ |
| 조민경 | feature/sorting | sorting/ |
| 홍석민 | feature/yolo | vision/runtime/automatic/yolo_top_inspector.*, 학습 vision/top_yolo/ |
| 우지훈 | feature/opencv | vision/runtime/automatic/camera_frames.*, vision/runtime/camera_capture/, vision/runtime/side_inspection/, server/api/ |
| 김승환 | feature/flask | server/flask_app/, server/database/ |

pc_bridge/ 담당은 미정이다. 다른 담당 폴더나 공통 계약 변경은 먼저 협의하고 작업 보고에 이유·영향·합의 내용을 남긴다.

아래는 **홍석민의 feature/yolo 예시**다. 다른 담당자는 브랜치와 파일 경로를 표의 자기 것으로 바꾼다.

## 3. 최초 준비: 초대 수락 → 새 폴더 Clone → 내 브랜치

1. 팀장에게 정확한 GitHub 사용자명을 전달하고 Collaborator 초대를 수락한다. hsm1824(홍석민)는 수락·Write 권한이 확인됐다. 다른 팀원 상태는 [현재 현황](../PROJECT_STATUS.md)을 본다.
2. 본인 계정으로 Private 저장소 접근을 확인한다. GitHub 웹 로그인과 Git clone/push 인증은 별도일 수 있다. 비밀번호·토큰은 파일이나 명령에 적지 않는다.
3. Git 커밋 작성자는 본인 계정으로 설정한다. 개인 이메일 대신 자기 GitHub noreply 주소를 사용할 수 있다.
4. 새로운 부모 폴더에서 아래를 실행한다. 기존 개인 저장소의 .git/remote를 바꾸거나 같은 이름의 폴더를 덮어쓰지 않는다.

~~~powershell
git clone https://github.com/smlee11-hash/Moble-2nd-Team-Project.git
cd Moble-2nd-Team-Project
git switch --track origin/feature/yolo
git branch --show-current
git status
~~~

switch --track은 첫 설정 때만 쓴다. 이미 로컬 feature/yolo가 있으면 git switch feature/yolo를 사용한다. **main이면 편집·커밋·푸시를 시작하지 않는다.**

VS Code에서도 저장소 Clone → 폴더 열기 → 브랜치 선택으로 가능하다. Codex에는 이 팀 저장소와 본인 브랜치를 선택하고 AGENTS.md를 읽게 한다.

## 4. 작업 시작: 내 브랜치와 main의 변경 받기

자기 작업이 커밋된 깨끗한 상태인지 먼저 확인한다.

~~~powershell
git switch feature/yolo
git branch --show-current
git status
git fetch origin
git pull --ff-only
git merge origin/main
~~~

pull은 추적 중인 자기 원격 브랜치를 받고, merge origin/main은 팀장이 병합한 통합 변경을 받는다. main에서 개발하는 절차가 아니다. 충돌이나 fast-forward 실패가 있으면 강제 push/reset하지 말고 팀장·관련 담당자와 확인한다.

## 5. 개발·시험 → 파일별 확인 → Commit

기존 개인 코드가 있다면 필요한 소스를 담당 폴더로 복사하되 원본은 보존한다. .git·가상환경·인증정보·빌드 산출물까지 복사하지 않는다. 실행 방법·의존성·버전·설정 예시·실제 시험/미검증을 담당 README에 기록한다. 모델/데이터 대량 업로드는 기본 제외이며 명시 승인된 예외만 따로 관리한다.

~~~powershell
git branch --show-current
git status
git diff
git add -- vision/top_yolo/README.md
git diff --cached
git diff --cached --check
git commit -m "Document top YOLO setup and verification"
~~~

add 경로는 예시다. 실제 올릴 파일을 하나씩 확인해 명시한다. 비밀정보·개인 PC 경로·무관한 타 담당 변경·환경/운영 DB·불필요한 산출물을 확인한다. 구현 완료와 컴파일/모의·실물 검증 완료는 구분한다.

## 6. Push → 팀장에게 작업 보고

~~~powershell
git branch --show-current
git push origin feature/yolo
git fetch origin
git log --oneline origin/main..HEAD
git diff --stat origin/main...HEAD
git rev-parse --short HEAD
~~~

자기 원격 브랜치에 올랐는지 확인하고 아래를 팀에서 쓰는 기존 공유 채널로 전달한다. 별도 PR이나 Issue 생성은 필수가 아니다. Codex의 외부 메시지 전송을 자동 승인하는 규칙도 아니다.

~~~text
담당자 / 브랜치 / 검토할 커밋:
1. 변경한 기능과 실행 방법:
2. 실제 시험한 것: 환경·조건·결과:
3. 미검증 사항·남은 문제:
4. 공통 계약/다른 담당 영향·협의 내용·검토 요청 범위:
~~~

**팀원의 기본 제출은 여기까지다. PR 생성·main 병합은 팀장이 한다.**

## 7. 팀장: 브랜치 검토 → 수정/재검토 → PR 생성·병합

팀장은 GitHub 비교 화면의 base=main / compare=담당 feature 또는 아래 명령으로 변경을 확인한다. 로컬 작업을 덮어쓰거나 검토만을 위해 불필요하게 브랜치를 전환하지 않는다.

~~~powershell
git fetch origin
git log --oneline origin/main..origin/feature/yolo
git diff --stat origin/main...origin/feature/yolo
git diff origin/main...origin/feature/yolo
~~~

검토 기준은 현재 확정 범위, MCU 공정 소유권, 공통 인터페이스/ID·오류 처리, 다른 담당과의 충돌, 실행 재현성, 실제 시험 근거, 민감정보/산출물이다.

| 판단 | 후속 처리 |
| --- | --- |
| 수정 필요 | 문제·영향·수정 조건을 전달 → 팀원이 같은 feature에 수정·재푸시 → 재검토 |
| 검증 부족 | 무엇이 확인되지 않았는지 표시하고 필요한 시험/재현 근거를 요청 |
| 병합 가능 | 확인한 커밋·검증/미검증·영향을 정리하고 팀장이 PR 생성·최종 확인 |

코드상 적합성과 실제 장비 성공은 별개다. 실물 시험이 없는 코드를 시험 완료로 표시하지 않으며, 시험 준비 코드는 그 범위를 명시해 판단한다. 검토한 커밋 이후 새 커밋이 올라오면 변경분을 다시 본다.

병합 가능할 때 **팀장**이 Pull requests → New pull request → base: main / compare: 담당 feature → Files changed 확인 → [PR 양식](../.github/pull_request_template.md) 작성 → Create pull request를 진행한다. 열린 PR이 있다면 중복 생성하지 않고 변경 커밋을 확인한다.

팀장이 PR의 최종 변경과 충돌 여부를 다시 확인한 뒤 Create a merge commit으로 병합한다. 자동 일괄 병합·squash/rebase merge는 사용하지 않는다. 팀장 본인 작업도 근거를 남기고 가능한 동료 검토를 받는다. GitHub 자가승인이나 존재하지 않는 필수 CI를 완료로 기록하지 않는다.

## 8. 병합 뒤 같은 브랜치 계속 사용

본인 작업을 보존·커밋한 뒤 다음을 실행한다.

~~~powershell
git switch feature/yolo
git fetch origin
git pull --ff-only
git merge origin/main
git push origin feature/yolo
git status
~~~

feature는 삭제하지 않는다. 이력 rebase/force push 없이 main을 merge한다. 이후 같은 브랜치에서 다음 기능을 작업한다. 팀장의 로컬 main 통합 시험도 깨끗한 상태에서만 하며 main에서 개발·직접 push하지 않는다.

## 9. 권한·설정과 오류 대응

- 현재 Private, 기본 main, merge commit 허용, squash/rebase merge·자동 병합·병합 후 브랜치 자동 삭제 끔을 확인했다.
- main 보호는 이전 조회에서403/업그레이드 요구로 **미적용**이다. 현재 설정을 보호 적용 완료로 기록하지 않는다.
- Collaborator Write는 저장소 쓰기 권한이며 "자기 브랜치만"의 기술적 접근 제한이 아니다. 담당 feature만 push·팀장만 PR 생성/병합은 팀 운영 규칙이다.
- main에서 실수로 편집했다면 commit/push하지 않고 상태를 확인한다. reset --hard로 작업을 지우지 않는다.
- push 거부/충돌은 브랜치·인증·원격 변경과 담당자를 확인한다. --force 또는 한쪽 파일 전체 덮어쓰기로 해결하지 않는다.
- Private404/인증 오류는 초대 수락·계정·URL·Git 인증부터 확인한다. 공개로 바꾸지 않는다.
- 비밀정보 노출은 값을 재공유하지 않고 팀장에게 알린다. 자격증명 폐기와 이력 처리 방식은 별도 협의한다.

권한 확인·작업 보고·계약 변경은 [팀 관리 안내](TEAM_MANAGEMENT.md), 실제 진행은 [STATUS](../PROJECT_STATUS.md)를 따른다.

공식 참고: [개인 저장소 권한](https://docs.github.com/en/repositories/managing-your-repositorys-settings-and-features/repository-access-and-collaboration/permission-levels-for-a-personal-account-repository), [보호 브랜치](https://docs.github.com/en/repositories/configuring-branches-and-merges-in-your-repository/managing-protected-branches/about-protected-branches), [장기 브랜치와 병합 방식](https://docs.github.com/en/pull-requests/reference/pull-request-merges).

## 10/19 팀장 요청의 일회성 공통 최신화

팀장이 본인 변경의 main 반영과6개 feature 최신화를 명시 위임했다. 이번에는 검토한 feature/arduino를 PR·merge commit으로 main에 반영하고 각 feature가 그 main을 포함하도록 정상 병합한다. 팀원 고유 변경은 해당 feature에 유지하며 main에 함께 승인한 것이 아니다. 이후에도 팀원은 커밋·푸시·보고까지, 팀장은 검토·PR·병합을 담당한다.

원격 동기화 후 팀원은 본인 미커밋 작업을 보존·커밋하고 본인 브랜치에서 git fetch origin → git pull --ff-only로 받는다. 로컬 분기로 실패하면 force/reset 대신 팀장에게 확인한다.
