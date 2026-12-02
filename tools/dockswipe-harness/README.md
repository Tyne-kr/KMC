# DockSwipe 검증 하네스 (macOS 업데이트 후 Space 전환 고장 진단용)

macOS 메이저 업데이트 후 "휠 클릭+드래그 Space 전환"이 안 되면, KMC를 재빌드하기 **전에**
이 도구로 어느 방식이 살아있는지 먼저 확인한다. (재빌드 = 권한 재부여 필요하므로 비용이 큼)

2026-10-14 macOS 27.0.1에서 이 도구로 원인을 확정했다:
기존 CGEvent 필드 방식 = 반응 없음 / IOHIDEvent 페이로드 방식 = Space 전환 성공.

## 빌드

```bash
cd tools/dockswipe-harness
clang -O1 -o harness harness.c -framework CoreFoundation -framework CoreGraphics -framework IOKit -framework ApplicationServices
clang -O1 -o spaces spaces.c -framework CoreFoundation
swiftc -O -o fswin fswin.swift
```

## 사용 (입력 없음 → 안전)

```bash
./harness info        # 권한(AX) 상태 + Space 목록
./harness roundtrip   # 새 방식 이벤트를 만들어 시스템에서 되읽기 (PASS면 조립 정상)
./spaces              # 모든 디스플레이의 Space
```

## 실제 전환 A/B 테스트 (화면이 넘어감)

Space가 2개 이상 필요. 없으면 `fswin`이 임시 전체화면 창으로 하나 만들어 준다
(정지 파일이 생기거나 90초가 지나면 스스로 전체화면 해제 후 종료).

```bash
./fswin /tmp/fswin.stop &      # READY_FULLSCREEN 출력까지 대기
./harness legacy left          # 기존 방식
./harness new left             # 새 방식
./harness new right
touch /tmp/fswin.stop          # 정리
```

결과 줄의 `SWITCHED` / `NO CHANGE`로 판정. 방향 규칙: KMC의 `.swipeRight`(부호 -1)는
자연스러운 스크롤 켜짐 환경에서 **왼쪽** Space로 이동했다 (2026-10-14 실측).

## 실행 권한

`harness`가 이벤트를 보내려면 실행 주체(터미널/Claude 앱)에 손쉬운 사용 권한이 있어야 한다.
`./harness info`의 `AXIsProcessTrusted=1`로 확인.
