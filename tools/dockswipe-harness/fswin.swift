// Temporary full-screen window to create a second Space for the DockSwipe A/B test.
// Exits full screen and quits when the stop file appears, or after 90 s no matter what.
import Cocoa

let stopPath = CommandLine.arguments.count > 1 ? CommandLine.arguments[1] : "/tmp/kmc-fswin-stop"
try? FileManager.default.removeItem(atPath: stopPath)

let app = NSApplication.shared
app.setActivationPolicy(.regular)

let win = NSWindow(
    contentRect: NSRect(x: 300, y: 300, width: 640, height: 360),
    styleMask: [.titled, .closable, .resizable, .miniaturizable],
    backing: .buffered, defer: false)
win.title = "KMC Space 전환 테스트 (자동으로 닫힙니다)"
win.collectionBehavior = [.fullScreenPrimary]
let label = NSTextField(labelWithString: "KMC Space 전환 실험용 임시 창입니다. 잠시 후 자동으로 닫힙니다.")
label.font = .systemFont(ofSize: 22, weight: .medium)
label.frame = NSRect(x: 30, y: 160, width: 600, height: 40)
win.contentView?.addSubview(label)
win.makeKeyAndOrderFront(nil)
app.activate(ignoringOtherApps: true)

NotificationCenter.default.addObserver(forName: NSWindow.didEnterFullScreenNotification, object: win, queue: .main) { _ in
    print("READY_FULLSCREEN"); fflush(stdout)
}
NotificationCenter.default.addObserver(forName: NSWindow.didExitFullScreenNotification, object: win, queue: .main) { _ in
    print("EXITED_FULLSCREEN"); fflush(stdout)
}

func shutdown() {
    if win.styleMask.contains(.fullScreen) { win.toggleFullScreen(nil) }
    DispatchQueue.main.asyncAfter(deadline: .now() + 2.5) {
        print("QUIT"); fflush(stdout)
        NSApp.terminate(nil)
    }
}

DispatchQueue.main.asyncAfter(deadline: .now() + 0.8) { win.toggleFullScreen(nil) }

Timer.scheduledTimer(withTimeInterval: 0.3, repeats: true) { t in
    if FileManager.default.fileExists(atPath: stopPath) { t.invalidate(); shutdown() }
}
DispatchQueue.main.asyncAfter(deadline: .now() + 90) { shutdown() }

app.run()
