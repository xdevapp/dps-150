// SPDX-License-Identifier: GPL-3.0-or-later
import AppKit
import Charts
import CoreImage.CIFilterBuiltins
import DPS150Kit
import DPSBridgeKit
import SwiftUI
import UserNotifications

func fmt(_ v: Double?, _ dec: Int, _ unit: String = "") -> String {
    v.map { String(format: "%.\(dec)f", $0) + (unit.isEmpty ? "" : " " + L(unit)) } ?? "—"
}

func counter(_ x: Double?, _ milli: String, _ full: String) -> String {
    x.map { let c = counterDigits($0); return c.value + " " + L(c.milli ? milli : full) } ?? "—"
}

// ---- app -----------------------------------------------------------------

final class AppDelegate: NSObject, NSApplicationDelegate, UNUserNotificationCenterDelegate {
    func applicationDidFinishLaunching(_ n: Notification) {
        NSApp.setActivationPolicy(.regular)   // needed when launched without a bundle (swift run)
        NSApp.activate(ignoringOtherApps: true)
        if Bundle.main.bundleIdentifier != nil {   // see notify()
            let c = UNUserNotificationCenter.current()
            c.delegate = self
            c.requestAuthorization(options: [.alert, .sound]) { _, _ in }
        }
        Updater.shared.check(manual: false)
    }

    /// Show the end-of-charge banner even when the window is frontmost.
    func userNotificationCenter(_ c: UNUserNotificationCenter, willPresent n: UNNotification,
                                withCompletionHandler done: @escaping (UNNotificationPresentationOptions) -> Void) {
        done([.banner, .sound])
    }

    /// In bridge mode the app keeps serving clients from the menu bar.
    func applicationShouldTerminateAfterLastWindowClosed(_ app: NSApplication) -> Bool { !AppModel.shared.bridgeOn }

    func applicationShouldTerminate(_ app: NSApplication) -> NSApplication.TerminateReply {
        let m = AppModel.shared
        if m.engine.chargeNeedsApp && !confirm(L("Идёт заряд. Выключить выход и выйти?")) { return .terminateCancel }
        if m.updating != nil && !confirm(L("Идёт установка прошивки. Если выйти, её придётся повторить. Выйти?"), danger: true) { return .terminateCancel }
        m.stopRecording()
        m.disconnect()
        return .terminateNow
    }
}

/// Release 1.0.0 from GitHub was "ge.dps150.control"; from 1.0.1 every build is
/// "dps150.control", so its settings live in another domain and a user coming
/// from 1.0.0 would find the app reset. Once, on the first launch, what the old
/// build saved is copied over — only keys this build has no value for yet.
/// In the App Store sandbox the old domain cannot be read and there is nothing
/// to copy: the store build has always had this identifier.
func adoptSettingsOfOldIdentifier() {
    let d = UserDefaults.standard
    let done = "adoptedSettingsOf1.0.0"
    guard !d.bool(forKey: done) else { return }
    if let old = d.persistentDomain(forName: "ge.dps150.control") {
        for (key, value) in old where d.object(forKey: key) == nil {
            d.set(value, forKey: key)
        }
    }
    d.set(true, forKey: done)
}

@main struct DPS150App: App {
    @NSApplicationDelegateAdaptor(AppDelegate.self) var delegate

    // Before anything reads a setting: AppModel.shared is created on first use,
    // which is in `body`, and it reads its settings as it is created.
    init() { adoptSettingsOfOldIdentifier() }

    var body: some Scene {
        Window(appName, id: "main") {
            ContentView(m: .shared)
                .modifier(AppLook())
                .frame(minWidth: 1160, minHeight: 800)
                .background(.black)
        }
        .commands {
            CommandGroup(after: .appInfo) {
                Button("Проверить обновления…") { Updater.shared.check(manual: true) }
                    .disabled(!Updater.shared.enabled)
            }
            CommandGroup(replacing: .saveItem) {
                Button("Экспорт графика в CSV…") { AppModel.shared.exportCSV() }.keyboardShortcut("s")
            }
        }
        Settings {
            SettingsView(m: .shared)
                .modifier(AppLook())
                .frame(width: 700, height: 600)
                .background(.black)
        }
        MenuBarExtra(appName, systemImage: "bolt.horizontal.circle", isInserted: .constant(AppModel.shared.bridgeOn)) {
            BridgeMenu(m: .shared)
        }
    }
}

/// Menu bar item, present while bridge mode is on: the window may be closed.
struct BridgeMenu: View {
    @Bindable var m: AppModel
    @Environment(\.openWindow) private var openWindow

    var body: some View {
        Text(m.bridgeStatusText)
        Divider()
        Button("Открыть окно") {
            openWindow(id: "main")
            NSApp.activate(ignoringOtherApps: true)
        }
        Button("Выключить мост") { m.bridgeOn = false }
        Button("Завершить") { NSApp.terminate(nil) }
    }
}

extension AppModel {
    var bridgeStatusText: String {
        let s = bridgeStatus
        if let e = s.error { return L("Мост не запущен: %@", e) }
        guard s.running, let port = s.port else { return L("Мост выключен") }
        return L("Мост работает: %@:%d · клиентов: %d", ProcessInfo.processInfo.hostName, Int(port), s.clients)
    }
}

private func qrImage(_ text: String) -> NSImage? {
    let f = CIFilter.qrCodeGenerator()
    f.message = Data(text.utf8)
    guard let out = f.outputImage?.transformed(by: CGAffineTransform(scaleX: 8, y: 8)) else { return nil }
    let rep = NSCIImageRep(ciImage: out)
    let img = NSImage(size: rep.size)
    img.addRepresentation(rep)
    return img
}

// ---- small widgets -------------------------------------------------------

/// What every window of the app shares, see Theme.swift.
struct AppLook: ViewModifier {
    func body(content: Content) -> some View {
        content
            .font(.ui(15))
            .foregroundStyle(cText)
            .tint(cAccent)
            .buttonStyle(KeyStyle())
            .groupBoxStyle(TileGroupStyle())
            .preferredColorScheme(.dark)
    }
}

/// Numeric field with a stepper; the value is always clamped to range.
struct NumField: View {
    @Binding var value: Double
    let range: ClosedRange<Double>
    let decimals: Int
    let step: Double
    let unit: String
    var onCommit: () -> Void = {}

    var body: some View {
        let clamped = Binding(get: { value },
                              set: { value = min(max($0, range.lowerBound), range.upperBound) })
        HStack(spacing: 4) {
            TextField("", value: clamped, format: .number.precision(.fractionLength(decimals)))
                .textFieldStyle(.plain)
                .multilineTextAlignment(.trailing)
                .monospacedDigit()
                .padding(.horizontal, 6).padding(.vertical, 3)
                .background(.black)
                .frame(minWidth: 70)
                .onSubmit(onCommit)
            Text(LocalizedStringKey(unit)).foregroundStyle(cDim)
            Stepper("", value: clamped, in: range, step: step).labelsHidden()
        }
    }
}

/// Large setpoint: a field and big ▼▲ buttons (step 0.1, with ⌥ — 0.01, hold to repeat).
struct BigSetpoint: View {
    let label: String
    @Binding var value: Double
    let range: ClosedRange<Double>
    let decimals: Int
    let unit: String
    let onSubmit: () -> Void
    let onBump: () -> Void

    private func bump(_ dir: Double) {
        let d = NSEvent.modifierFlags.contains(.option) ? 0.01 : 0.1
        value = min(max(value + dir * d, range.lowerBound), range.upperBound)
        onBump()
    }

    var body: some View {
        let clamped = Binding(get: { value },
                              set: { value = min(max($0, range.lowerBound), range.upperBound) })
        HStack(spacing: 6) {
            TextField(L(label), value: clamped, format: .number.precision(.fractionLength(decimals)))
                .textFieldStyle(.plain)
                .multilineTextAlignment(.trailing)
                .font(.ui(32)).monospacedDigit()
                .foregroundStyle(.white)
                .padding(.horizontal, 8).padding(.vertical, 4)
                .background(.black)
                .onSubmit(onSubmit)
            Text(LocalizedStringKey(unit)).font(.ui(18)).foregroundStyle(cDim).frame(width: 16)
            ForEach([-1.0, 1.0], id: \.self) { dir in
                Button { bump(dir) } label: {
                    Image(systemName: dir < 0 ? "chevron.down" : "chevron.up")
                        .font(.system(size: 16, weight: .bold))
                        .frame(width: 22, height: 30)
                }
                .buttonRepeatBehavior(.enabled)
                .help("Шаг 0.1, с ⌥ — 0.01")
                .accessibilityLabel(L(label) + (dir < 0 ? " −" : " +"))
            }
        }
    }
}

private let protections: [(label: String, reg: UInt8, kp: KeyPath<DeviceState, Double?>,
                           hi: Double, dec: Int, unit: String)] = [
    ("OVP — перенапряжение выхода", Reg.ovp, \.ovp, 32, 2, "В"),
    ("OCP — перегрузка по току", Reg.ocp, \.ocp, 5.5, 3, "А"),
    ("OPP — перегрузка по мощности", Reg.opp, \.opp, 160, 1, "Вт"),
    ("OTP — перегрев", Reg.otp, \.otp, 100, 0, "°C"),
    ("LVP — низкое входное напряжение", Reg.lvp, \.lvp, 30, 2, "В"),
]

/// Protection thresholds; compact — for the charger screen (just "OVP" etc. instead of the full label).
struct ProtectionsGrid: View {
    @Bindable var m: AppModel
    var compact = false

    var body: some View {
        Grid(alignment: .leading, verticalSpacing: compact ? 6 : 10) {
            ForEach(protections, id: \.reg) { p in
                GridRow {
                    Text(compact ? String(p.label.prefix(3)) : L(p.label)).help(L(p.label))
                    NumField(value: Binding(get: { m.protEdit[p.reg] ?? 0 }, set: { m.protEdit[p.reg] = $0 }),
                             range: 0...p.hi, decimals: p.dec, step: pow(10, -Double(p.dec)), unit: p.unit)
                        .frame(width: compact ? 150 : 170)
                    Button("Записать") { m.writeProtection(p.reg) }.disabled(!m.connected)
                    Text(compact ? fmt(m.state[keyPath: p.kp], p.dec)
                                 : L("сейчас: %@", fmt(m.state[keyPath: p.kp], p.dec, p.unit)))
                        .foregroundStyle(cDim).help("Текущее значение в приборе")
                }
            }
        }
        .padding(6)
    }
}

/// The one big action of a screen.
private func bigKey(_ text: String, stop: Bool, _ action: @escaping () -> Void) -> some View {
    Button(action: action) { Text(text).font(.ui(22)).frame(maxWidth: .infinity).padding(6) }
        .buttonStyle(KeyStyle(fill: stop ? cStop : cGo))
}

// ---- main window ---------------------------------------------------------

struct ContentView: View {
    @Bindable var m: AppModel
    @Bindable var updater = Updater.shared

    private var s: DeviceState { m.state }
    private var vMax: Double { s.maxVoltage.flatMap { $0 > 0 ? ($0 * 100).rounded() / 100 : nil } ?? 30 }
    private var iMax: Double { s.maxCurrent.flatMap { $0 > 0 ? ($0 * 1000).rounded() / 1000 : nil } ?? 5.1 }

    var body: some View {
        VStack(spacing: 8) {
            connectionBar
            HStack(alignment: .top, spacing: 8) {
                VStack(spacing: tileGap) {
                    meter
                    switch m.tab {
                    case 1: chargeControls
                    case 2: programControls
                    default: supplyControls
                    }
                    Spacer()
                }
                .frame(width: 360)
                VStack(spacing: 8) {
                    if m.tab == 1 { chargeSetup }
                    if m.tab == 2 { ProgramEditor(m: m, vMax: vMax) }
                    plotPane
                }
            }
            Text(m.status).foregroundStyle(cDim)
                .frame(maxWidth: .infinity, alignment: .leading)
        }
        .padding(12)
        .sheet(isPresented: Binding(get: { updater.available != nil },
                                    set: { if !$0 { updater.available = nil } })) {
            if let rel = updater.available { UpdateSheet(u: updater, rel: rel) }
        }
        // one sheet at a time: the app first
        .sheet(isPresented: Binding(get: { updater.firmware != nil && updater.available == nil },
                                    set: { if !$0 && updater.available == nil { updater.firmware = nil } })) {
            if let rel = updater.firmware { FirmwareSheet(u: updater, m: m, rel: rel) }
        }
    }

    private var connectionBar: some View {
        HStack {
            Picker("Порт:", selection: $m.port) {
                ForEach(m.ports, id: \.self) { Text(($0.contains("usbmodem") ? "★ " : "") + $0).tag($0) }
                Text("Эмулятор (демо, без прибора)").tag(demoPort)
            }
            .frame(width: 320)
            .disabled(m.connected)
            Button { m.refreshPorts() } label: { Image(systemName: "arrow.clockwise") }
                .help("Обновить список портов")
                .disabled(m.connected)
            Button(m.connected ? L("Отключить") : L("Подключить")) { m.toggleConnection() }
                .disabled(m.updating != nil)
            Text(m.connLabel).foregroundStyle(m.connColor)
            Spacer()
            Segments($m.tab, [(L("Блок питания"), 0), (L("Зарядник"), 1), (L("Программа"), 2)]).frame(width: 360)
            SettingsLink { Image(systemName: "gearshape") }
                .help("Настройки: защиты и прибор (⌘,)")
        }
    }

    // ---- left column: readings and controls ----------------------------------

    private var fault: String? { s.protection.flatMap { $0.isEmpty ? nil : $0 } }

    private var panel: (state: PanelState, title: String) {
        if let fault { return (.fault, "⚠︎ " + fault) }
        if m.charging { return (.charge, L("ЗАРЯД")) }
        if s.outputOn { return (.on, L("ВКЛ")) }
        return m.progRunning ? (.pause, L("ПАУЗА")) : (.off, L("ВЫКЛ"))
    }

    @ViewBuilder private var meter: some View {
        MainPanel(panel.state, title: panel.title, mode: s.outputOn ? s.mode ?? "" : "",
                  notes: ["OVP " + fmt(s.ovp, 2, "В"), "OCP " + fmt(s.ocp, 2, "А"),
                          m.outOnSince.map { fmtDur(monotonic() - $0) } ?? "00:00"],
                  volts: fmt(s.outVoltage, 2), amps: fmt(s.outCurrent, 3), digits: 70)
            .fixedSize(horizontal: false, vertical: true)
        HStack(spacing: tileGap) {
            Tile(L("Уст. V"), fmt(s.setVoltage, 2, "В"))
            Tile(L("Уст. I"), fmt(s.setCurrent, 3, "А"))
        }
        HStack(spacing: tileGap) {
            Tile("", fmt(s.outPower, 2, "Вт"))
            Tile("", counter(s.capacityAh, "мА·ч", "А·ч"))
            Tile("", counter(s.energyWh, "мВт·ч", "Вт·ч"))
        }
        HStack(spacing: tileGap) {
            Tile(L("Вход"), fmt(s.inputVoltage, 2, "В"))
            Tile(L("Темп."), fmt(s.temperature, 1, "°C"))
        }
    }

    @ViewBuilder private var supplyControls: some View {
            bigKey(m.progRunning ? L("■ Остановить программу") : m.outputBusy ? L("Выключить выход") : L("Включить выход"), stop: m.outputBusy) { m.toggleOutput() }
            .keyboardShortcut(.return, modifiers: .command)
            .help("⌘↩ — переключить выход")
            .disabled(!m.connected)

            GroupBox("Уставки") {
                VStack(spacing: 6) {
                    BigSetpoint(label: "Напряжение", value: $m.spV, range: 0...vMax, decimals: 2, unit: "В",
                                onSubmit: m.applySetpoints, onBump: m.applySetpointsSoon)
                    BigSetpoint(label: "Ток", value: $m.spI, range: 0...iMax, decimals: 3, unit: "А",
                                onSubmit: m.applySetpoints, onBump: m.applySetpointsSoon)
                    Button { m.applySetpoints() } label: { Text("Установить").frame(maxWidth: .infinity) }
                        .disabled(!m.connected)
                }
                .disabled(m.charging || m.progRunning)   // ChargeController or the device owns the setpoints
            }

            GroupBox("Пресеты M1–M6 (клик — применить, правый клик — записать)") {
                LazyVGrid(columns: Array(repeating: GridItem(.flexible(), spacing: tileGap), count: 2), spacing: tileGap) {
                    ForEach(1...6, id: \.self) { n in
                        Button { m.loadPreset(n) } label: {
                            Text(s.presets.count >= n
                                 ? String(format: "M%d  %.2fV %.3fA", n, s.presets[n - 1].v, s.presets[n - 1].i)
                                 : "M\(n)")
                                .monospacedDigit().frame(maxWidth: .infinity)
                        }
                        .contextMenu {
                            Button(L("Записать %.2f В / %.3f А в M%d", m.spV, m.spI, n)) {
                                m.savePreset(n)
                            }
                        }
                    }
                }
                .disabled(!m.connected || m.charging || m.progRunning)
            }

            GroupBox("Счётчик Ah / Wh") {
                Button { m.toggleMetering() } label: {
                    Text(s.meteringOn ? L("Остановить счётчик") : L("Включить счётчик")).frame(maxWidth: .infinity)
                }
                .disabled(!m.connected)
            }
    }

    /// Everything here is done by the device itself: the app writes the program and presses start.
    @ViewBuilder private var programControls: some View {
        bigKey(m.progRunning ? L("■ Остановить программу") : L("▶︎ Запустить программу"), stop: m.progRunning) { m.toggleProgram() }
        .disabled(m.extras == nil || m.charging)
        Text(m.progStatus).font(.ui(17)).frame(maxWidth: .infinity, alignment: .leading)
        Text("Программу выполняет сам прибор: она продолжится, даже если закрыть приложение или вынуть кабель. Остановить её можно здесь или кнопкой RUN на приборе. Ток ограничен текущей уставкой тока. Во время паузы выход выключен, но включится сам.")
            .font(.ui(13)).foregroundStyle(cDim)
            .frame(maxWidth: .infinity, alignment: .leading)
    }

    // ---- plot ----------------------------------------------------------------

    private static let windows: [(String, Double)] = [
        ("30 с", 30), ("1 мин", 60), ("5 мин", 300), ("15 мин", 900), ("1 ч", 3600), ("6 ч", 21600), ("Всё", 0),
    ]

    private var xDomain: ClosedRange<Double> {
        guard let first = m.plot.first, let last = m.plot.last else { return 0...1 }
        let lo = m.window > 0 ? last.t - m.window : first.t
        return lo...max(last.t, lo + 1)
    }

    private func chart(_ kp: KeyPath<Sample, Double>, _ color: Color, _ unit: String) -> some View {
        Chart(m.plot) {
            LineMark(x: .value("t", $0.t), y: .value(unit, $0[keyPath: kp]))
                .foregroundStyle(color)
                .lineStyle(StrokeStyle(lineWidth: 2))
        }
        .chartPlotStyle { $0.background(.black) }
        .chartXScale(domain: xDomain)
        .chartYScale(domain: .automatic(includesZero: false))
        .chartYAxisLabel(L(unit))
    }

    private var plotPane: some View {
        VStack {
            HStack {
                Picker("Окно:", selection: $m.window) {
                    ForEach(Self.windows, id: \.1) { Text(LocalizedStringKey($0.0)).tag($0.1) }
                }
                .frame(width: 170)
                Toggle("Мощность", isOn: $m.showPower)
                Toggle("Пауза", isOn: $m.paused)
                Spacer()
                Button("Очистить") { m.clearPlot() }
                Button(m.recording ? L("■ Идёт запись") : L("● Запись CSV")) { m.toggleRecording() }
                    .buttonStyle(KeyStyle(fill: m.recording ? cStop : nil))
            }
            chart(\.v, cV, "В")
            chart(\.i, cI, "А")
            if m.showPower { chart(\.p, cP, "Вт") }
            Text("время, с").font(.ui(13)).foregroundStyle(cDim)
        }
    }

    // ---- charging ------------------------------------------------------------

    private var chargeSetup: some View {
        HStack(alignment: .top, spacing: 10) {
            GroupBox("Заряд АКБ") {
                Grid(alignment: .leading, verticalSpacing: 6) {
                    Segments($m.chChem, chemistries.indices.map { (L(chemistries[$0].name), $0) }).gridCellColumns(2)
                    if m.isNiMH {
                        GridRow {
                            Text("Число банок")
                            NumField(value: $m.chCells, range: 1...12, decimals: 0, step: 1, unit: "шт.")
                        }
                    } else {
                        GridRow {
                            Text("Профиль")
                            Picker("", selection: $m.chProfile) {
                                // Iterate over elements, not indices: when the chemistry changes, SwiftUI may
                                // call a stale closure with an index beyond the new list.
                                ForEach(Array(m.chem.profiles.enumerated()), id: \.offset) {
                                    Text(LocalizedStringKey($0.element.name)).tag($0.offset)
                                }
                            }
                            .labelsHidden()
                            .id(m.chChem)
                        }
                    }
                    GridRow {
                        Text(LocalizedStringKey(m.isNiMH ? "Предел напряжения" : "Конечное напряжение"))
                        NumField(value: $m.chV, range: 1...max(3, vMax), decimals: 2, step: 0.01, unit: "В")
                    }
                    GridRow {
                        Text("Ёмкость банки")
                        NumField(value: $m.chCap, range: 50...50000, decimals: 0, step: 100, unit: "мА·ч")
                    }
                    if m.chem.rates.count > 1 {
                        GridRow {
                            Text("Скорость")
                            Picker("", selection: $m.chCrate) {
                                ForEach(m.chem.rates, id: \.c) { Text(LocalizedStringKey($0.name)).tag($0.c) }
                            }
                            .labelsHidden()
                        }
                    }
                    Button("Подобрать ток и порог по ёмкости") { m.autoChargeParams() }.gridCellColumns(2)
                    GridRow {
                        Text("Ток заряда (CC)")
                        NumField(value: $m.chI, range: 0.01...5.1, decimals: 3, step: 0.01, unit: "А")
                    }
                    GridRow {
                        Text("Стоп, когда ток в CV ниже")
                        NumField(value: $m.chCut, range: 0.005...2, decimals: 3, step: 0.005, unit: "А")
                    }
                    GridRow {
                        Text("Таймаут")
                        NumField(value: $m.chMax, range: 5...1440, decimals: 0, step: 5, unit: "мин")
                    }
                    if m.isNiMH {
                        GridRow {
                            Text("Стоп по ёмкости (150 %)")
                            Text(fmt(m.chCap * nimhOvercharge, 0, "мА·ч")).monospacedDigit()
                        }
                    }
                }
                .padding(6)
                .disabled(m.charging)
            }
            GroupBox("Защиты") { ProtectionsGrid(m: m, compact: true) }
        }
    }

    @ViewBuilder private var chargeControls: some View {
        bigKey(m.charging ? L("■ Остановить заряд") : L("▶︎ Начать заряд"), stop: m.charging) { m.toggleCharge() }
        .disabled(!m.connected)
        Text(m.chargeStatus).font(.ui(17)).frame(maxWidth: .infinity, alignment: .leading)
        if m.chem.experimental {
            Text("⚠︎ Экспериментально: эта химия проверена только на эмуляторе, не на реальном аккумуляторе. Не отходите от аккумулятора во время заряда.")
                .font(.ui(14)).foregroundStyle(cPause)
                .frame(maxWidth: .infinity, alignment: .leading)
        }
        Text((s.charge != nil
              ? L("Заряд ведёт сам прибор: он продолжится, даже если закрыть приложение или вынуть кабель. Остановить его можно здесь или кнопкой RUN на приборе. Когда в режиме CV ток держится ниже порога 10 с, прибор выключит выход. Аварийный стоп — при срабатывании защиты, напряжении выше цели на 0.15 В и по таймауту. OVP и OCP на время заряда прибор ставит сам.") + "\n\n" + L(m.chem.note)
              : L("Как это работает: блок сам держит ток (CC), а у конечного напряжения переходит в CV, и ток начинает падать. Когда в CV ток держится ниже порога 10 с, выход выключается и приходит уведомление. Аварийный стоп — при срабатывании защиты, напряжении выше цели на 0.15 В, по таймауту и при потере связи. На время заряда Mac не засыпает.")
             + "\n\n"
             + L(m.chem.note) + " "
             + L("Перед стартом приложение предложит выставить OVP и OCP чуть выше конечного напряжения и тока заряда — это аппаратная страховка, если программа зависнет. После заряда прежние значения вернутся сами.")))
            .font(.ui(13)).foregroundStyle(cDim)
            .frame(maxWidth: .infinity, alignment: .leading)
    }
}

// ---- program of the device ------------------------------------------------

struct ProgramEditor: View {
    @Bindable var m: AppModel
    let vMax: Double

    private func seconds(_ v: Binding<Double>) -> some View {
        NumField(value: v, range: StepProgram.seconds, decimals: 1, step: 0.5, unit: "с").frame(width: 150)
    }

    private func times(_ v: Binding<Int>) -> some View {
        HStack {
            NumField(value: Binding(get: { Double(v.wrappedValue) }, set: { v.wrappedValue = Int($0) }),
                     range: 0...Double(StepProgram.maxTimes), decimals: 0, step: 1, unit: "").frame(width: 150)
            Text("0 — до остановки").foregroundStyle(cDim)
        }
    }

    var body: some View {
        GroupBox("Программа выхода") {
            if m.extras == nil {
                Text(m.connected
                     ? "Эта функция есть только в прошивке из этого проекта, начиная с версии 0.6.0. У подключённого прибора другая прошивка."
                     : "Подключите прибор с прошивкой 0.6.0 или новее.")
                    .foregroundStyle(cDim).frame(maxWidth: .infinity, alignment: .leading).padding(6)
            } else {
                VStack(alignment: .leading, spacing: 8) {
                    Segments($m.prog.cycles, [(L("Шаги по списку"), false), (L("Циклы вкл/выкл"), true)]).frame(width: 320)
                    if m.prog.cycles { cycles } else { list }
                    Button("Записать в прибор без запуска") { m.saveProgram() }
                }
                .frame(maxWidth: .infinity, alignment: .leading)
                .padding(6)
                .disabled(m.progRunning)
            }
        }
    }

    private var cycles: some View {
        Grid(alignment: .leading, verticalSpacing: 6) {
            GridRow { Text("Включён"); seconds($m.prog.on) }
            GridRow { Text("Выключен"); seconds($m.prog.off) }
            GridRow { Text("Циклов"); times($m.prog.cycleTimes) }
            GridRow {
                Text("Напряжение")
                Text(L("%@ В — уставка блока питания", fmt(m.state.setVoltage, 2))).foregroundStyle(cDim)
            }
        }
    }

    private var list: some View {
        Grid(alignment: .leading, verticalSpacing: 6) {
            ForEach(Array(m.prog.steps.enumerated()), id: \.offset) { k, _ in
                GridRow {
                    Text(L("Шаг %d", k + 1))
                    NumField(value: step(k, \.v), range: 0...vMax, decimals: 2, step: 0.1, unit: "В").frame(width: 150)
                    seconds(step(k, \.s))
                    Button { m.prog.steps.remove(at: k) } label: { Image(systemName: "minus.circle") }
                        .buttonStyle(.borderless).accessibilityLabel(L("Удалить шаг %d", k + 1))
                    Text(m.prog.steps[k].v == 0 ? L("выход выключен") : "").foregroundStyle(cDim)
                }
            }
            GridRow {
                Button("Добавить шаг") { m.prog.steps.append(.init(v: m.prog.steps.last?.v ?? 5, s: 1)) }
                    .disabled(m.prog.steps.count >= StepProgram.maxSteps).gridCellColumns(2)
            }
            GridRow { Text("Повторов"); times($m.prog.times).gridCellColumns(4) }
        }
    }

    /// By index, but safe after a removal: SwiftUI may still read a row that is going away.
    private func step(_ k: Int, _ kp: WritableKeyPath<StepProgram.Step, Double>) -> Binding<Double> {
        Binding(get: { m.prog.steps.indices.contains(k) ? m.prog.steps[k][keyPath: kp] : 0 },
                set: { if m.prog.steps.indices.contains(k) { m.prog.steps[k][keyPath: kp] = $0 } })
    }
}

/// The limits a preset carries: the device sets them when the preset is loaded.
struct PresetLimitsGrid: View {
    let m: AppModel
    @State private var edit: [Int: [Double]] = [:]   // what is typed and not written yet

    private func value(_ n: Int, _ k: Int) -> Double { edit[n]?[k] ?? m.extras?.cells[n - 1][k] ?? 0 }
    private func field(_ n: Int, _ k: Int) -> Binding<Double> {
        Binding(get: { value(n, k) }, set: { x in
            var e = [value(n, 0), value(n, 1)]
            e[k] = x
            edit[n] = e
        })
    }

    var body: some View {
        Grid(alignment: .leading, verticalSpacing: 6) {
            ForEach(1...6, id: \.self) { n in
                GridRow {
                    Text("M\(n)")
                    NumField(value: field(n, 0), range: 0...30, decimals: 2, step: 0.1, unit: "В").frame(width: 150)
                    NumField(value: field(n, 1), range: 0...5.1, decimals: 3, step: 0.1, unit: "А").frame(width: 150)
                    Button("Записать") {
                        m.setPresetLimits(n, ovp: value(n, 0), ocp: value(n, 1))
                        edit[n] = nil
                    }
                    .disabled(edit[n] == nil)
                }
            }
        }
        .padding(6)
    }
}

// ---- settings: protections and device ------------------------------------

struct SettingsView: View {
    @Bindable var m: AppModel
    private var s: DeviceState { m.state }

    var body: some View {
        TabView {
            protectTab.tabItem { Text("Защиты") }
            deviceTab.tabItem { Text("Прибор") }
            bridgeTab.tabItem { Text("Мост") }
        }
        .padding(12)
    }

    private var protectTab: some View {
        VStack(alignment: .leading, spacing: 12) {
            GroupBox("Пороги защит (хранятся в приборе)") { ProtectionsGrid(m: m) }
            Text("Справа — текущее значение в приборе. Значения подгружаются при подключении.")
                .foregroundStyle(cDim)
            if m.extras != nil {
                GroupBox("Свои OVP и OCP у пресетов (0 — не менять)") { PresetLimitsGrid(m: m) }
            }
            Spacer()
        }
        .padding(10)
    }

    // ---- bridge --------------------------------------------------------------

    private var bridgeTab: some View {
        HStack(alignment: .top, spacing: 16) {
            VStack(alignment: .leading, spacing: 12) {
                Toggle("Режим моста: управление с iPad или iPhone по Wi-Fi", isOn: $m.bridgeOn)
                Text(m.bridgeStatusText).foregroundStyle(m.bridgeStatus.error == nil ? cDim : cBad)
                Text("Пока мост включён, Mac не засыпает, а приложение остаётся в строке меню и после закрытия окна. Управлять может только клиент, сопряжённый по QR-коду; остальные в локальной сети могут только смотреть.")
                    .font(.ui(14)).foregroundStyle(cDim)
                GroupBox("Мягкие лимиты (0 — без лимита)") {
                    HStack {
                        NumField(value: $m.limitV, range: 0...30, decimals: 2, step: 0.5, unit: "В")
                        NumField(value: $m.limitI, range: 0...5.1, decimals: 3, step: 0.1, unit: "А")
                        Button("Записать") { m.applyLimits() }
                    }
                    .padding(6)
                }
                Text("Выше лимитов не пропустит ни одна команда — ни из этого окна, ни с iPad или iPhone, ни заряд.")
                    .font(.ui(14)).foregroundStyle(cDim)
                Spacer()
            }
            if let link = m.bridgeLink, let qr = qrImage(link) {
                VStack {
                    Image(nsImage: qr).interpolation(.none).resizable().frame(width: 190, height: 190)
                    Text("Отсканируйте в приложении на iPad или iPhone").font(.ui(14))
                    Text(m.bridgeStatus.deviceBound
                         ? "Код привязан к этому DPS-150: сопряжённое приложение работает с ним через любой мост."
                         : "Подключите DPS-150: до тех пор код действует только для этого моста.")
                        .font(.ui(13)).foregroundStyle(cDim).multilineTextAlignment(.center)
                        .fixedSize(horizontal: false, vertical: true).frame(width: 190)
                    Text(link).font(.ui(11)).foregroundStyle(cDim).textSelection(.enabled)
                        .lineLimit(3).frame(width: 190)
                }
            }
        }
        .padding(10)
    }

    // ---- device --------------------------------------------------------------

    private func byteStepper(_ title: String, _ kp: KeyPath<DeviceState, Int?>, _ range: ClosedRange<Int>,
                             _ set: @escaping (Int) -> Void) -> some View {
        Stepper(L(title) + ": " + (s[keyPath: kp].map(String.init) ?? "—"),
                value: Binding(get: { s[keyPath: kp] ?? range.lowerBound }, set: set),
                in: range)
    }

    private func delay(_ ms: Int) -> String { ms == 0 ? L("выключен") : L("%@ с", String(format: "%g", Double(ms) / 1000)) }

    private var deviceTab: some View {
        Form {
            Section("Информация") {
                LabeledContent("Модель", value: s.model ?? "—")
                LabeledContent("Железо", value: s.hwVersion ?? "—")
                LabeledContent("Прошивка", value: s.fwVersion ?? "—")
                if let done = m.updating {
                    ProgressView(value: done) { Text("Установка прошивки… Не отключайте кабель") }
                } else {
                    Button("Обновить прошивку…") { m.updateFirmware() }.disabled(!m.canUpdateFirmware)
                }
                LabeledContent("Пределы выхода", value: s.maxVoltage == nil ? "—"
                    : L("до %@ В / %@ А (зависит от входа)", fmt(s.maxVoltage, 2), fmt(s.maxCurrent ?? 5.1, 2)))
            }
            Section("Экран и звук") {
                byteStepper("Яркость", \.brightness, 1...10, m.setBrightness)
                byteStepper("Громкость", \.volume, 0...10, m.setVolume)
            }
            .disabled(!m.connected)
            if let e = m.extras {
                Section("Поведение выхода") {
                    Picker("Предохранитель", selection: Binding(get: { e.fuse }, set: m.setFuse)) {
                        ForEach(DeviceExtras.fuseOptions, id: \.self) { Text(delay($0)).tag($0) }
                    }
                    Text("Выключает выход, если нагрузка держит ток на ограничении дольше этого времени. Для заряда его нужно выключить.")
                        .font(.ui(14)).foregroundStyle(cDim)
                    Picker("Плавный пуск", selection: Binding(get: { e.ramp }, set: m.setRamp)) {
                        ForEach(DeviceExtras.rampOptions, id: \.self) { Text(delay($0)).tag($0) }
                    }
                }
            }
            Section("Кнопки прибора") {
                Toggle("Не блокировать кнопки и ручку прибора", isOn: $m.panelFree)
                Text("Прибор блокирует панель, пока приложение держит с ним связь. С этой настройкой связь открывается только на время обмена: кнопки и ручка работают, замок на экране прибора мигает, а показания приходят раз в две секунды вместо двух раз в секунду. На время заряда панель блокируется в любом случае.")
                    .font(.ui(14)).foregroundStyle(cDim)
            }
            Section("Приложение") {
                LabeledContent("Версия", value: Updater.shared.current)
                if Updater.shared.enabled {
                    Button("Проверить обновления…") { Updater.shared.check(manual: true) }
                }
            }
        }
        .formStyle(.grouped)
    }
}
