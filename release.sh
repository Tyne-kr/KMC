#!/bin/bash
# KMC 배포용 설치 파일(DMG) 생성
#   Developer ID 서명 → 앱 공증·스테이플 → DMG 제작·서명 → DMG 공증·스테이플 → Gatekeeper 검증
#
# 1회 준비 (본인이 직접 실행 — 암호는 화면에 표시되지 않고 키체인에만 저장됨):
#   1) account.apple.com → 로그인 및 보안 → 앱 암호 → 새 앱 암호 생성
#   2) xcrun notarytool store-credentials "KMC-notary" --apple-id "<Apple ID>" --team-id "<팀 ID>"
#      (팀 ID = 'Developer ID Application: 이름 (팀ID)' 의 괄호 안 값)
#
# 사용:  bash release.sh                          → build/KMC_v<VERSION>.dmg
#        KMC_NOTARY_PROFILE=<이름> bash release.sh  (프로필 이름을 다르게 저장했을 때)
set -euo pipefail
cd "$(dirname "$0")"

PROFILE="${KMC_NOTARY_PROFILE:-KMC-notary}"
VERSION="$(sed -n 's/^VERSION="\(.*\)"$/\1/p' build-app.sh)"
APP="build/KMC_v${VERSION}.app"
DMG="build/KMC_v${VERSION}.dmg"

die() { echo "오류: $*" >&2; exit 1; }

echo "=== [0/6] 사전 점검 (v${VERSION}) ==="
SIGN_ID="$(security find-identity -v -p codesigning | awk -F'"' '/Developer ID Application/ {print $2; exit}')"
[ -n "$SIGN_ID" ] || die "키체인에 'Developer ID Application' 인증서가 없습니다."
xcrun notarytool history --keychain-profile "$PROFILE" >/dev/null 2>&1 \
    || die "공증 프로필 '$PROFILE'을 찾을 수 없습니다. 이 파일 상단의 1회 준비를 먼저 해 주세요."
echo "인증서: $SIGN_ID / 공증 프로필: $PROFILE"

echo "=== [1/6] 빌드 + Developer ID 서명 ==="
KMC_SIGN_IDENTITY="$SIGN_ID" bash build-app.sh
SIG="$(codesign -dvv "$APP" 2>&1)"
grep -q "Authority=Developer ID Application" <<<"$SIG" || die "Developer ID 서명이 아닙니다."
grep -q "^Timestamp=" <<<"$SIG"                     || die "보안 타임스탬프가 없습니다 (네트워크 확인 후 재시도)."
grep -q "flags=.*runtime" <<<"$SIG"                 || die "강화 런타임이 켜져 있지 않습니다."

# $1 = 제출할 파일. Accepted가 아니면 공증 로그를 출력하고 중단.
notarize() {
    local out id status
    echo "공증 제출: $1 (보통 1~5분)"
    out="$(xcrun notarytool submit "$1" --keychain-profile "$PROFILE" --wait --output-format json)" || true
    id="$(plutil -extract id raw -o - - <<<"$out" 2>/dev/null || true)"
    status="$(plutil -extract status raw -o - - <<<"$out" 2>/dev/null || true)"
    echo "공증 결과: ${status:-알 수 없음} (id: ${id:-없음})"
    if [ "$status" != "Accepted" ]; then
        [ -n "$id" ] && xcrun notarytool log "$id" --keychain-profile "$PROFILE" >&2
        die "공증 실패: $1"
    fi
}

echo "=== [2/6] 앱 공증 + 스테이플 (오프라인 첫 실행 대비) ==="
ZIP="build/KMC_v${VERSION}-notarize.zip"
ditto -c -k --norsrc --keepParent "$APP" "$ZIP"
notarize "$ZIP"
xcrun stapler staple "$APP"
rm -f "$ZIP"

echo "=== [3/6] DMG 만들기 ==="
STAGE="$(mktemp -d)"
MNT="$(mktemp -d)"
trap 'hdiutil detach "$MNT" >/dev/null 2>&1 || true; rm -rf "$STAGE" "$MNT"' EXIT
# 사용자 Mac에는 버전 없는 고정 이름(KMC.app)으로 설치 → 업데이트 시 덮어쓰기
ditto "$APP" "$STAGE/KMC.app"
ln -s /Applications "$STAGE/Applications"
rm -f "$DMG"
hdiutil create -volname "KMC ${VERSION}" -srcfolder "$STAGE" -ov -format UDZO "$DMG" >/dev/null

echo "=== [4/6] DMG 서명 ==="
codesign --force --timestamp --sign "$SIGN_ID" "$DMG"

echo "=== [5/6] DMG 공증 + 스테이플 ==="
notarize "$DMG"
xcrun stapler staple "$DMG"

echo "=== [6/6] Gatekeeper 검증 (다운로드한 사용자와 같은 판정) ==="
spctl -a -t open --context context:primary-signature -vv "$DMG"
xcrun stapler validate "$DMG"
hdiutil attach "$DMG" -nobrowse -readonly -mountpoint "$MNT" >/dev/null
spctl -a -t exec -vv "$MNT/KMC.app"
xcrun stapler validate "$MNT/KMC.app"
hdiutil detach "$MNT" >/dev/null

echo ""
echo "=== 완료: $DMG ==="
shasum -a 256 "$DMG"
