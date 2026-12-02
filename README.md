# KMC (Keyboard Mouse Control)

macOS menu bar utility that combines scroll reversal, mouse gesture-based Space switching, Caps Lock delay removal, and F1-F12 function key restoration in a single lightweight app.

> **Note:** 현재 UI는 한국어로 제공됩니다. This app is currently developed for Korean users.

<p align="center">
  <img src="screenshot.png" width="420" alt="KMC Settings">
</p>

<p align="center">
  <a href="https://github.com/Tyne-kr/KMC/releases/latest"><b>Download the latest KMC</b></a>
</p>

## Why?

Jc가 MacBook Pro에서 Logitech G309 게이밍 마우스와 외장 키보드를 사용하던 중 겪은 불편함에서 시작된 프로젝트입니다.

- G309는 게이밍 마우스라 Logi Options+를 지원하지 않아 **스크롤 방향 반전**을 자체 설정할 수 없었고,
- 트랙패드의 **전체 화면 앱 쓸어넘기기**를 마우스로 대체할 방법이 없었으며,
- macOS의 **Caps Lock 한/영 전환 딜레이**가 빠른 타이핑을 방해했고,
- 외장 키보드에서 **F1~F12가 볼륨/밝기 등 미디어키로 동작**하여 엑셀 시트의 셀 편집(F2)이나 크롬 개발자 콘솔(F12) 같은 표준 기능키 단축키를 사용할 수 없었습니다.

이 네 가지 문제를 해결하기 위해 별도 프로그램 4개를 설치하는 대신, 하나의 가벼운 메뉴바 앱으로 직접 만들었습니다.

---

This project started when Jc encountered daily frustrations using a Logitech G309 gaming mouse with an external keyboard on a MacBook Pro.

- The G309 doesn't support Logi Options+, so there was no way to **reverse scroll direction** natively.
- There was no way to replicate the trackpad's **fullscreen app swipe gesture** with a mouse.
- The **Caps Lock delay for Korean/English input switching** on macOS was disrupting fast typing.
- External keyboard **F1-F12 keys acted as media keys** (volume, brightness) instead of standard function keys — making shortcuts like cell editing in Excel (F2) or opening Chrome DevTools (F12) impossible.

Instead of installing four separate utilities, Jc built a single lightweight menu bar app to solve all of them.

## Features

### 1. Scroll Reversal
- Independent mouse / trackpad reversal
- Vertical and horizontal axis control
- Adjustable scroll step multiplier
- Based on [Scroll Reverser](https://github.com/pilotmoon/Scroll-Reverser) (Apache 2.0)

### 2. Space Switching Gesture
- Hold a configurable mouse button + move left/right to switch between fullscreen apps / Spaces
- Uses synthetic DockSwipe events for native macOS animation
- **macOS 27 support (v2.0.1):** macOS 27 stopped reading the legacy DockSwipe event fields, which silently broke Space switching. On macOS 27+ KMC attaches the gesture as an IOHIDEvent payload instead (legacy encoding kept for macOS 26 and earlier)
- Adjustable movement threshold (50-500px)
- Direction inversion option (natural / standard)
- Continuous swipe support (multiple switches in a single hold)
- Works with any HID button including vendor-specific buttons (e.g., Logitech G309 DPI button)

### 3. Caps Lock Delay Removal
- Eliminates the ~0.5s Caps Lock delay for Korean/English input switching
- Remaps Caps Lock → F18 via `hidutil` (bypasses all macOS Caps Lock special handling)
- Automatically sets F18 as the input source shortcut (no manual setup)
- Re-applied on app launch and wake from sleep

### 4. F1~F12 Standard Function Keys
- **External keyboard**: Intercepts media key events (NX_SYSDEFINED) via CGEventTap and converts them back to standard F1-F12 keyboard events
- **Internal keyboard**: Toggles macOS system preference (`com.apple.keyboard.fnState`) with one click
- Works in all apps including Chrome DevTools (F12)
- No Karabiner Elements required

### Menu Bar Indicator
- 4 colored dots below the mouse icon show which features are active
- Green = enabled, gray = disabled
- Dark mode compatible

## Requirements

- macOS 13.5+
- Accessibility permission (for event taps)
- Input Monitoring permission (for HID device access)

## Install

1. Download the [latest release](https://github.com/Tyne-kr/KMC/releases/latest) — a `.dmg` from v2.0.3 on, a `.zip` for v2.0.2 and earlier
2. Open the `.dmg` and drag **KMC** onto **Applications** (for a `.zip`, unzip it and move `KMC_v{VERSION}.app` there)
3. Launch KMC from Applications (it lives in the menu bar)
4. Grant **Accessibility** and **Input Monitoring** when asked, then turn on the features you want

From v2.0.3, KMC is signed with a Developer ID and notarized by Apple, so it opens without a Gatekeeper warning and keeps its permissions when you install a newer version over it. Releases up to v2.0.2 are ad-hoc signed: if macOS blocks the first launch, allow it in **System Settings → Privacy & Security**, and grant the permissions again after each update.

> **설치 (한국어):** [최신 릴리스](https://github.com/Tyne-kr/KMC/releases/latest)에서 받아 설치한 뒤 실행하고, **손쉬운 사용**과 **입력 모니터링** 권한을 허용하세요. 메뉴바에 아이콘이 생깁니다. v2.0.3부터는 애플 공증을 받은 `.dmg`라서 열어서 **KMC**를 **Applications** 폴더로 끌어다 놓기만 하면 되고, 새 버전을 덮어써도 권한이 그대로 유지됩니다. v2.0.2까지는 `.zip`이라 처음 실행이 막히면 **시스템 설정 → 개인정보 보호 및 보안**에서 허용해야 하고, 업데이트할 때마다 권한을 다시 허용해야 합니다.

## Build

No Xcode required. Uses Swift Package Manager:

```bash
bash build-app.sh
```

The built app will be at `build/KMC_v{VERSION}.app` (a zip is generated alongside it). If a **Developer ID Application** certificate is in the keychain, it is used automatically (hardened runtime), so macOS keeps the permission grants across rebuilds; otherwise the app is ad-hoc signed and must be re-granted after every rebuild.

### Release (maintainer)

```bash
bash release.sh   # sign → notarize app → build DMG → notarize DMG → Gatekeeper check
```

One-time setup — store notarization credentials in the keychain (use an app-specific password from account.apple.com):

```bash
xcrun notarytool store-credentials "KMC-notary" --apple-id "<Apple ID>" --team-id "<Team ID>"
```

## Test

Value-based regression tests guard the enum/keycode assumptions the event
pipeline depends on (e.g. the `NSTouchPhaseStationary(4)` ≠ `NSEvent.Phase.stationary(2)`
trap that caused the v1.9.3 trackpad misdetection):

```bash
swift test
```

Saved feature preferences survive permission resets: features turn back on as soon as both permissions are granted again.

If Space switching stops working after a macOS update, [`tools/dockswipe-harness`](tools/dockswipe-harness) A/B-tests the synthetic gesture encodings directly, without rebuilding the app (instructions in its README, Korean).

## How It Works

| Feature | Mechanism |
|---------|-----------|
| Scroll Reversal | Dual CGEventTap (active for modification, passive for touch detection) |
| Space Switching | IOHIDManager (button detection) + CGEventTap (movement tracking) + synthetic DockSwipe events |
| Caps Lock Fix | `hidutil` UserKeyMapping + `defaults write` symbolic hotkeys |
| F1~F12 Keys | CGEventTap (NX_SYSDEFINED interception) + async CGEvent posting with `hidSystemState` source |

## Acknowledgements

This project would not have been possible without the incredible work of the open source community.

### [Scroll Reverser](https://github.com/pilotmoon/Scroll-Reverser) by [@pilotmoon](https://github.com/pilotmoon) (Nick Moore)

A heartfelt and sincere thank you to Nick Moore for creating and open-sourcing Scroll Reverser. Your elegant implementation of dual CGEventTap architecture — with its precise mouse/trackpad source detection, touch-count tracking, and careful event field ordering — became the foundation upon which KMC was built. Without your meticulous work on scroll event handling, this project simply would not exist. Your code taught us how macOS processes scroll events at the deepest level, and that understanding inspired us to build additional features far beyond scroll reversal — including Space switching via synthetic DockSwipe events and media key interception for F-key restoration. We are deeply grateful for your generosity in sharing this work with the community under the Apache 2.0 license.

### [Mac Mouse Fix](https://github.com/noah-nuebling/mac-mouse-fix) by [@noah-nuebling](https://github.com/noah-nuebling) (Noah Nuebling)

Sincere thanks to Noah Nuebling for the extraordinary reverse engineering work on macOS gesture internals. The synthetic DockSwipe event structure — with its undocumented CGEvent fields, phase sequences, and stuck-bug workarounds — was instrumental in implementing native Space switching with the same fluid animation as a real trackpad swipe. Your dedication to documenting these internals made it possible for others to build upon them. KMC's macOS 27 support follows your discovery that DockSwipes now travel as an attached IOHIDEvent (commit `f92d2d53a`), with the `SLEventSetIOHIDEvent` setter and the progress/velocity sign normalization from the community pull requests #1936 and #2077 (@timmyagentic).

### [Karabiner-Elements](https://github.com/pqrs-org/Karabiner-Elements) by [@tekezo](https://github.com/tekezo)

Thanks to tekezo for the Karabiner-Elements project, which served as the definitive reference for macOS HID device classification — particularly the internal keyboard detection approach using `kIOHIDBuiltInKey`, transport type, and product name matching that enabled KMC to correctly distinguish between built-in and external keyboards.

## License

Apache License 2.0 — see [LICENSE](LICENSE)

## Author

Jc
