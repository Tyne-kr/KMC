#!/bin/bash
set -e

APP_NAME="G309MouseTool"
BUNDLE_NAME="KMC"
BUNDLE_ID="com.jc.kmc"
VERSION="2.0.3"
BUILD_DIR=".build/release"
APP_DIR="build/KMC_v${VERSION}.app"

echo "=== 기존 빌드 삭제 ==="
rm -rf build/
# -x: 프로세스 이름 정확 일치만 종료 (-f substring 매칭은 무관한 프로세스 오살 위험)
pkill -x G309MouseTool 2>/dev/null || true
sleep 1

echo "=== Building KMC v${VERSION} (Release) ==="
swift build -c release

echo "=== Creating .app bundle ==="
mkdir -p "${APP_DIR}/Contents/MacOS"
mkdir -p "${APP_DIR}/Contents/Resources"

# Copy executable
cp "${BUILD_DIR}/${APP_NAME}" "${APP_DIR}/Contents/MacOS/${APP_NAME}"

# Generate Info.plist
cat > "${APP_DIR}/Contents/Info.plist" << PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleName</key>
    <string>${BUNDLE_NAME}</string>
    <key>CFBundleDisplayName</key>
    <string>${BUNDLE_NAME}</string>
    <key>CFBundleIdentifier</key>
    <string>${BUNDLE_ID}</string>
    <key>CFBundleVersion</key>
    <string>${VERSION}</string>
    <key>CFBundleShortVersionString</key>
    <string>${VERSION}</string>
    <key>CFBundleExecutable</key>
    <string>${APP_NAME}</string>
    <key>CFBundlePackageType</key>
    <string>APPL</string>
    <key>CFBundleIconFile</key>
    <string>AppIcon</string>
    <key>LSMinimumSystemVersion</key>
    <string>13.5</string>
    <key>LSUIElement</key>
    <true/>
    <key>LSApplicationCategoryType</key>
    <string>public.app-category.utilities</string>
    <key>NSHumanReadableCopyright</key>
    <string>KMC - Keyboard Mouse Control by Jc</string>
</dict>
</plist>
PLIST

# Copy app icon
ICON_SRC="Sources/G309MouseTool/Resources/AppIcon.icns"
if [ -f "$ICON_SRC" ]; then
    cp "$ICON_SRC" "${APP_DIR}/Contents/Resources/AppIcon.icns"
    echo "아이콘 복사 완료"
else
    echo "경고: 앱 아이콘 없음 ($ICON_SRC)" >&2
fi

# PkgInfo
echo -n "APPL????" > "${APP_DIR}/Contents/PkgInfo"

# Code signing
#   Developer ID (auto-detected, or KMC_SIGN_IDENTITY="..."): a stable identity, so macOS
#   keeps the Accessibility / Input Monitoring grants across rebuilds and updates.
#   Hardened runtime + secure timestamp are required for notarization (release.sh).
#   No Developer ID in the keychain (or KMC_SIGN_IDENTITY=-): ad-hoc, local use only —
#   every rebuild then invalidates the permission grants.
echo "=== Code signing ==="
SIGN_ID="${KMC_SIGN_IDENTITY:-$(security find-identity -v -p codesigning 2>/dev/null | awk -F'"' '/Developer ID Application/ {print $2; exit}')}"
if [ -n "$SIGN_ID" ] && [ "$SIGN_ID" != "-" ]; then
    if ! codesign --force --options runtime --timestamp --sign "$SIGN_ID" "${APP_DIR}"; then
        echo "경고: 타임스탬프 서버에 연결하지 못해 타임스탬프 없이 서명합니다 (이 Mac에서는 사용 가능, 공증은 불가)" >&2
        codesign --force --options runtime --timestamp=none --sign "$SIGN_ID" "${APP_DIR}"
    fi
    echo "서명: ${SIGN_ID} (강화 런타임)"
else
    codesign --force --sign - "${APP_DIR}"
    echo "서명: ad-hoc (로컬 전용 — 재빌드마다 권한 재허용 필요)"
fi
codesign --verify --strict "${APP_DIR}"
echo "서명 완료: $(codesign -dv "${APP_DIR}" 2>&1 | grep Identifier)"

# Release zip (ditto preserves bundle structure + signature; --norsrc drops ._* AppleDouble noise)
echo "=== 배포용 zip 생성 ==="
ditto -c -k --norsrc --keepParent "${APP_DIR}" "build/KMC_v${VERSION}.zip"
echo "zip: build/KMC_v${VERSION}.zip"

echo ""
echo "=== 빌드 완료! ==="
echo "앱: $(pwd)/${APP_DIR}"
echo ""
echo "실행: open \"${APP_DIR}\""
echo ""
