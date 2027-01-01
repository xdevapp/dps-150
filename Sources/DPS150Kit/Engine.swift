// SPDX-License-Identifier: GPL-3.0-or-later
// Engine: the single owner of the device (or of the emulator). Holds the device
// state, runs the charge (with our firmware 0.8.0 and later the device runs it), watches the link and enforces the soft limits. No UI:
// the Mac window and the bridge server are both just subscribers.
//
// Everything runs on one private serial queue. Public methods are synchronous
// and may be called from any thread — except from inside a subscriber callback
// delivered on a queue the engine is waiting for (use the default: async to main).
import DPSBridgeKit
import Foundation

public let demoPort = "__demo__"

public enum EngineError: LocalizedError, Equatable {
    case notConnected
    case limit                 // above the soft limits; the engine never clamps silently
    case busy                  // a charge or a program is running: manual control is rejected
    case outputOn              // a program starts only with the output off
    case fuseOn                // the device's fuse would end a charge at once: CC is how a charge works
    case unsupported           // the firmware of the device has no such function
    case badProgram            // nothing to run, or out of range
    case protection(String)    // the device reports an active protection

    /// Stable code for the bridge API.
    public var code: String {
        switch self {
        case .notConnected: "not_connected"
        case .limit: "limit"
        case .busy: "program_running"
        case .protection: "protection"
        case .outputOn: "output_on"
        case .fuseOn: "fuse_on"
        case .unsupported: "unsupported"
        case .badProgram: "bad_value"
        }
    }

    public var errorDescription: String? {
        switch self {
        case .notConnected: L("Прибор не подключён")
        case .limit: L("Значение выше мягкого лимита")
        case .busy: L("Идёт заряд или программа — ручное управление заблокировано")
        case .protection(let p): L("На приборе активна защита %@ — выход не включён.", p)
        case .outputOn: L("Сначала выключите выход")
        case .fuseOn: L("Включён предохранитель прибора: он прервёт заряд, как только ток дойдёт до ограничения. Выключите его в настройках.")
        case .unsupported: L("Нужна прошивка прибора 0.6.0 или новее")
        case .badProgram: L("Нужен хотя бы один шаг с напряжением; время шага — от 0.1 до 6000 с")
        }
    }
}

/// Soft limits: no command and no charge may exceed them. nil — no limit.
public struct Limits: Equatable {
    public var vmax: Double?
    public var imax: Double?
    public init(vmax: Double? = nil, imax: Double? = nil) {
        self.vmax = vmax
        self.imax = imax
    }
}

public struct ChargeParams {
    public var v: Double
    public var i: Double
    public var cutoff: Double
    public var maxMin: Double
    public var maxMah: Double?
    public init(v: Double, i: Double, cutoff: Double, maxMin: Double, maxMah: Double? = nil) {
        self.v = v
        self.i = i
        self.cutoff = cutoff
        self.maxMin = maxMin
        self.maxMah = maxMah
    }
}

/// A protection threshold worth writing for the time of a charge (hardware safeguard).
public struct ChargeGuard: Equatable {
    public let reg: UInt8
    public let value: Double
    public let old: Double
}

public final class Engine {
    public enum Event {
        case opened(demo: Bool)
        case closed
        /// After every applied frame: the full state, what the frame updated and its register.
        case frame(DeviceState, UpdateKind, reg: UInt8)
        case silent                              // no data from the device for over 3 s
        case lost(String, wasCharging: Bool)     // link lost; `.closed` has already been sent
        case limitsChanged
        case chargeStatus(String)
        /// byUser: stopped on request (stop, output off, estop, disconnect) — not an alarm.
        case chargeFinished(String, ok: Bool, byUser: Bool)
        /// The device's own program, started here or with its keys.
        case programStatus(String)
        case programFinished(String, ok: Bool, byUser: Bool)
        case fuse                                // the device's fuse has switched the output off
    }

    private let q = DispatchQueue(label: "dps150.engine")
    private let defaults: UserDefaults
    private let timer: DispatchSourceTimer
    private let charger = ChargeController()
    private var subs: [(DispatchQueue, (Event) -> Void)] = []
    private var dev: Device?
    private var fake: FakeDPS150?
    private var serial: String?   // USB serial number of the connected unit, see deviceSerial
    private var gen = 0          // filters out frames from a previous connection
    private var state = DeviceState()
    private var activity: NSObjectProtocol?
    private var chargeAsked: Double?   // when the device was told to charge; nil once it has answered
    private var userStop = false   // the charge is being stopped on request, see stopCharge(_:)

    public init(defaults: UserDefaults = .standard) {
        self.defaults = defaults
        timer = DispatchSource.makeTimerSource(queue: q)
        charger.onStatus = { [unowned self] in emit(.chargeStatus($0)) }
        charger.onFinished = { [unowned self] msg, ok in
            if let activity { ProcessInfo.processInfo.endActivity(activity) }
            activity = nil
            dev?.setPanelFree(storedPanelFree)   // the charge held the session open, see startCharge
            emit(.chargeFinished(msg, ok: ok, byUser: userStop))
        }
        timer.schedule(deadline: .now() + 2, repeating: 2)
        timer.setEventHandler { [weak self] in self?.poll() }   // may fire while the last reference goes away
        timer.resume()
    }

    deinit {
        timer.cancel()
        close()
    }

    /// Events are delivered asynchronously on `queue`, in order.
    // ponytail: no unsubscribe and no backpressure (a stuck subscriber queue grows).
    // Add both when subscribers start to come and go.
    public func subscribe(on queue: DispatchQueue = .main, _ handler: @escaping (Event) -> Void) {
        q.sync { subs.append((queue, handler)) }
    }

    private func emit(_ e: Event) {
        for (queue, handler) in subs { queue.async { handler(e) } }
    }

    public var snapshot: DeviceState { q.sync { state } }
    public var isConnected: Bool { q.sync { dev != nil } }
    /// The USB serial number of the connected unit: what tells one DPS-150 from another, and
    /// what its pairing secret is made from. nil when nothing is connected, and for a device
    /// that reports none (the emulator, a port that is not USB).
    public var deviceSerial: String? { q.sync { serial } }
    public var isCharging: Bool { q.sync { charging } }
    /// The charge is run from here and ends with the connection; one run by the device goes on without the app.
    public var chargeNeedsApp: Bool { q.sync { charger.active } }
    private var charging: Bool { charger.active || state.charge?.running == true || chargeAsked != nil }
    private var programRunning: Bool { state.run?.running == true }

    // ---- connection ----------------------------------------------------------

    /// `demoPort` connects the emulator. Throws what `Device` throws (SerialError).
    public func connect(port: String) throws {
        if port == demoPort { return connect(emulator: FakeDPS150()) }
        try q.sync {
            close()
            let cb = callbacks()
            dev = try Device(port: port, panelFree: storedPanelFree, onFrame: cb.frame, onError: cb.error)
            serial = usbSerialNumber(ofPort: port)
            emit(.opened(demo: false))
        }
    }

    /// The engine takes ownership of the emulator and closes it on disconnect.
    /// `serial` stands in for the USB serial number the emulator does not have (tests).
    public func connect(emulator: FakeDPS150, serial: String? = nil) {
        q.sync {
            close()
            let cb = callbacks()
            fake = emulator
            self.serial = serial
            dev = Device(fd: emulator.clientFD, panelFree: storedPanelFree, onFrame: cb.frame, onError: cb.error)
            emit(.opened(demo: true))
        }
    }

    /// Stops a charge run from here (output off) and closes the port.
    public func disconnect() { q.sync { close(byUser: true) } }

    private func callbacks() -> (frame: (Frame) -> Void, error: (String) -> Void) {
        gen += 1
        let g = gen
        return ({ [weak self] f in self?.q.async { if self?.gen == g { self?.onFrame(f) } } },
                { [weak self] m in self?.q.async { if self?.gen == g { self?.lost(m) } } })
    }

    private func close(byUser: Bool = false) {
        guard let dev else { return }
        if byUser && charger.active {
            stopCharge(L("Отключение от прибора — заряд остановлен"))
        } else if charger.active {
            charger.stop(L("Отключение от прибора — заряд остановлен"), ok: false)
        }
        gen += 1
        dev.close()   // flushes the queue (including "output off") and closes the session
        self.dev = nil
        fake?.close()
        fake = nil
        serial = nil
        chargeAsked = nil
        state = DeviceState()
        emit(.closed)
    }

    private func lost(_ msg: String) {
        let wasCharging = charger.active
        // the program is the device's own: a pulled cable does not stop it; the same with its charge
        let msg = programRunning ? msg + "\n" + L("Программа на приборе продолжает работать.")
            : charging && !wasCharging ? msg + "\n" + L("Заряд продолжается: его ведёт сам прибор.") : msg
        close()
        emit(.lost(msg, wasCharging: wasCharging))
    }

    private func poll() {
        guard let dev else { return }
        dev.refresh(extras: state.extras != nil)   // catch changes made with the knob on the device
        let silent = monotonic() - dev.lastRx
        if silent > 3 { emit(.silent) }
        // The device sends telemetry every 0.5 s. If it is silent, the auto-stop is blind.
        if charger.active && silent > 5 { lost(L("Прибор не отвечает больше 5 с")) }
    }

    private func onFrame(_ f: Frame) {
        let was = state.run, wasCharge = state.charge
        guard let kind = apply(f, to: &state) else { return }
        emit(.frame(state, kind, reg: f.reg))
        if f.reg == Reg.firmwareVersion, state.mayHaveExtras { dev?.refresh(extras: true) }
        if f.reg == Reg.extras || f.reg == Reg.run, let now = state.run { onRun(was, now) }
        if f.reg == Reg.charge, let now = state.charge { onCharge(wasCharge, now) }
        charger.onUpdate(state, kind)
        if kind == .dump { restoreProtections() }
    }

    private func onRun(_ was: ProgramRun?, _ now: ProgramRun) {
        if now.running {
            let round = now.rounds > 0 ? L("повтор %d из %d", now.round + 1, now.rounds) : L("повтор %d", now.round + 1)
            emit(.programStatus(L("Шаг %d из %d", now.step + 1, now.steps) + " · " + round + " · "
                + (now.live ? "" : L("пауза") + " · ") + L("ещё %@", fmtDur(now.left.rounded(.up)))))
        } else if now.refusal != 0 {
            emit(.programFinished(L("Программа не запущена: %@", Self.refusal(now.refusal)), ok: false, byUser: true))
        } else if was?.running == true {
            let w = ProgramRun.Why.self
            switch now.why {
            case w.finished: emit(.programFinished(L("Программа выполнена"), ok: true, byUser: false))
            case w.key: emit(.programFinished(L("Программа остановлена кнопкой прибора"), ok: false, byUser: true))
            case w.pc: emit(.programFinished(L("Программа остановлена"), ok: false, byUser: true))
            case w.fuse: emit(.programFinished(L("Программа прервана: сработал предохранитель"), ok: false, byUser: false))
            case w.noStart: emit(.programFinished(L("Программа прервана: выход не включился"), ok: false, byUser: false))
            default: emit(.programFinished(L("Программа прервана: сработала защита или прибор выключил выход"), ok: false, byUser: false))
            }
        } else if let was, was.why != now.why, now.why == ProgramRun.Why.fuse {
            emit(.fuse)
        }
    }

    private func onCharge(_ was: ChargeRun?, _ now: ChargeRun) {
        let amount = fmtDur(now.elapsed)
        if now.running {
            chargeAsked = nil
            if now.low > 0 {
                return emit(.chargeStatus(L("CV, ток %.0f мА < порога — стоп через %.0f с", (state.outCurrent ?? 0) * 1000, Double(max(0, 10 - now.low)))))
            }
            return emit(.chargeStatus(L("%@ · %@ · %.0f мА·ч", now.cv ? L("CV (ток падает)") : L("CC (постоянный ток)"), amount, now.mah)))
        }
        if now.refusal != 0 {
            chargeAsked = nil
            return emit(.chargeFinished(L("Заряд не начат: %@", Self.chargeRefusal(now.refusal)), ok: false, byUser: true))
        }
        // an answer to a request sent before the start may still come after it
        guard was?.running == true || chargeAsked.map({ monotonic() - $0 > 3 }) == true else { return }
        let cancelled = was?.running != true && chargeAsked! < 0
        chargeAsked = nil
        if cancelled { return emit(.chargeFinished(L("Остановлено пользователем"), ok: false, byUser: true)) }
        switch now.state {
        case .done: emit(.chargeFinished(L("Заряжено: %.0f мА·ч за %@", now.mah, amount), ok: true, byUser: false))
        case .doneByCapacity: emit(.chargeFinished(L("Заряжено: %.0f мА·ч за %@ (стоп по ёмкости)", now.mah, amount), ok: true, byUser: false))
        case .overvoltage: emit(.chargeFinished(L("Напряжение выше цели — аварийный стоп"), ok: false, byUser: false))
        case .timeout: emit(.chargeFinished(L("Таймаут %@, заряд остановлен", amount), ok: false, byUser: false))
        case .noCurrent: emit(.chargeFinished(L("Ток не пошёл: банка не подключена или уже заряжена"), ok: false, byUser: false))
        case .noInput: emit(.chargeFinished(L("Входного напряжения не хватает, заряд остановлен"), ok: false, byUser: false))
        case .idle, .off, .running:
            let w = ProgramRun.Why.self
            switch now.why {
            case w.key: emit(.chargeFinished(L("Заряд остановлен кнопкой прибора"), ok: false, byUser: true))
            case w.pc: emit(.chargeFinished(L("Остановлено пользователем"), ok: false, byUser: true))
            case w.protection...: emit(.chargeFinished(L("Сработала защита %@, заряд остановлен", protectionStates[min(Int(now.why - w.protection), protectionStates.count - 1)]), ok: false, byUser: false))
            default: emit(.chargeFinished(L("Прибор выключил выход, заряд прерван"), ok: false, byUser: false))
            }
        }
    }

    /// charge_start_t of the firmware, and 6, 7 of its protocol.
    private static func chargeRefusal(_ code: UInt8) -> String {
        switch code {
        case 1: L("сначала выключите выход")
        case 2: L("у прибора нет калибровки")
        case 3: L("входного напряжения не хватает")
        case 4: L("напряжение на аккумуляторе выше конечного: проверьте тип")
        case 6: L("в меню прибора запрещено включать выход с компьютера")
        case 7: L("прибор не принимает такие значения")
        default: L("выход не включился")
        }
    }

    /// program_start_t of the firmware, and 6: not allowed in its menu.
    private static func refusal(_ code: UInt8) -> String {
        switch code {
        case 1: L("сначала выключите выход")
        case 2: L("у прибора нет калибровки")
        case 3: L("нет ни одного шага с напряжением")
        case 4: L("входного напряжения не хватает")
        case 6: L("в меню прибора запрещено включать выход с компьютера")
        default: L("выход не включился")
        }
    }

    // ---- soft limits ---------------------------------------------------------

    /// Leave the device's own buttons and knob working: the session with it is opened only
    /// around each exchange instead of being held (see `Device`). The readings then come every
    /// two seconds instead of twice a second, and the lock on the device's screen blinks.
    /// A charge holds the session open regardless — its automatic stop needs every reading —
    /// and gives the panel back when it ends.
    public var panelFree: Bool {
        get { q.sync { storedPanelFree } }
        set {
            q.sync {
                storedPanelFree = newValue
                dev?.setPanelFree(newValue && !charger.active)
            }
        }
    }

    private var storedPanelFree: Bool {
        get { defaults.bool(forKey: "panelFree") }
        set { defaults.set(newValue, forKey: "panelFree") }
    }

    public var limits: Limits {
        get { q.sync { storedLimits } }
        set {
            q.sync {
                storedLimits = newValue
                emit(.limitsChanged)
            }
        }
    }

    private var storedLimits: Limits {
        get {
            // absent key reads as 0 — "no limit"
            let v = defaults.double(forKey: "limitV"), i = defaults.double(forKey: "limitI")
            return Limits(vmax: v > 0 ? v : nil, imax: i > 0 ? i : nil)
        }
        set {
            defaults.set(newValue.vmax ?? 0, forKey: "limitV")
            defaults.set(newValue.imax ?? 0, forKey: "limitI")
        }
    }

    /// Also the trust boundary for values coming from the network: no NaN, nothing
    /// negative, nothing beyond what a DPS-150 can do at all (30 V, 5.1 A).
    private func check(v: Double?, i: Double?) throws {
        if let v, !(0...30).contains(v) { throw EngineError.limit }
        if let i, !(0...5.1).contains(i) { throw EngineError.limit }
        let l = storedLimits
        if let v, let m = l.vmax, v > m + 1e-6 { throw EngineError.limit }
        if let i, let m = l.imax, i > m + 1e-6 { throw EngineError.limit }
    }

    // ---- commands ------------------------------------------------------------

    private func device() throws -> Device {
        guard let dev else { throw EngineError.notConnected }
        return dev
    }

    private func manual() throws -> Device {
        let dev = try device()
        guard !charging, !programRunning else { throw EngineError.busy }
        return dev
    }

    public func set(v: Double? = nil, i: Double? = nil) throws {
        try q.sync {
            let dev = try manual()
            try check(v: v, i: i)
            if let v {
                raiseOvp(dev, for: v)
                dev.setVoltage(v)
            }
            if let i { dev.setCurrent(i) }
        }
    }

    /// Switching the output off during a charge aborts the charge; a program of the device stops too.
    public func setOutput(_ on: Bool) throws {
        try q.sync {
            let dev = try device()
            if charging {
                guard !on else { throw EngineError.busy }
                return stopCharge(L("Выход выключен вручную — заряд прерван"))
            }
            if on && programRunning { throw EngineError.busy }
            // setpoints dialed in with the knob (or older than the limits) count too
            if on { try check(v: state.setVoltage, i: state.setCurrent) }
            if on, let v = state.setVoltage { raiseOvp(dev, for: v) }
            dev.setOutput(on)
        }
    }

    /// An OVP below the setpoint (left over from a charge) trips as soon as the output is on.
    /// Only upwards, only for manual control: during a charge the OVP guards the cell.
    private func raiseOvp(_ dev: Device, for v: Double) {
        guard let ovp = state.ovp, ovp < v + 0.1 else { return }
        let new = min(v + 1, 30)   // 30 V is the highest OVP the device takes
        guard new > ovp else { return }
        dev.set(Reg.ovp, new)
        state.ovp = new            // the next command must not wait for the dump
        let key = String(Reg.ovp)
        if let old = protBackup[key], old < new { protBackup[key] = new }
    }

    /// Emergency stop: output off ahead of everything queued, the charge is aborted. Idempotent.
    public func estop() {
        q.sync {
            dev?.estop()
            stopCharge(L("Аварийный стоп"))
        }
    }

    /// Not during a charge: the capacity stop counts on the meter.
    public func setMetering(_ on: Bool) throws { try q.sync { try manual().setMetering(on) } }

    /// The setpoints of a preset, and with our firmware the limits it carries. n = 1...6
    public func applyPreset(_ n: Int) throws {
        try q.sync {
            let dev = try manual()
            guard state.presets.indices.contains(n - 1) else { return }
            let p = state.presets[n - 1]
            try check(v: p.v, i: p.i)
            let cell = state.extras.flatMap { $0.cells.indices.contains(n - 1) ? $0.cells[n - 1] : nil } ?? [0, 0]
            if cell[0] == 0 { raiseOvp(dev, for: p.v) } else { protBackup[String(Reg.ovp)] = nil }
            if cell[1] != 0 { protBackup[String(Reg.ocp)] = nil }
            if cell == [0, 0] {
                dev.setVoltage(p.v)
                dev.setCurrent(p.i)
            } else {
                // by the device: with the output on it waits until V and I are below the new limits
                dev.setExtras([(Reg.cell, [UInt8(n - 1)])])
            }
        }
    }

    /// n = 1...6
    public func savePreset(_ n: Int, v: Double, i: Double) throws {
        try q.sync {
            guard (1...6).contains(n) else { return }
            try device().setPreset(n, v: v, a: i)
        }
    }

    public func setProtection(_ reg: UInt8, _ value: Double) throws {
        try q.sync {
            guard (Reg.ovp...Reg.lvp).contains(reg) else { return }
            try device().set(reg, value)
            protBackup[String(reg)] = nil   // chosen by hand: do not restore over it
        }
    }

    public func setBrightness(_ v: Int) throws { try q.sync { try device().set(Reg.brightness, byte: UInt8(clamping: v)) } }
    public func setVolume(_ v: Int) throws { try q.sync { try device().set(Reg.volume, byte: UInt8(clamping: v)) } }

    // ---- functions of our own firmware -----------------------------------------

    private func extras() throws -> (Device, DeviceExtras) {
        let dev = try device()
        guard let e = state.extras else { throw EngineError.unsupported }
        return (dev, e)
    }

    /// Milliseconds, one of `DeviceExtras.fuseOptions` / `rampOptions`; nil — as it is.
    public func setOutputBehaviour(fuse: Int? = nil, ramp: Int? = nil) throws {
        try q.sync {
            let (dev, e) = try extras()
            let fuse = fuse ?? e.fuse, ramp = ramp ?? e.ramp
            guard DeviceExtras.fuseOptions.contains(fuse), DeviceExtras.rampOptions.contains(ramp) else { throw EngineError.limit }
            state.extras?.fuse = fuse   // a change of the other one right behind must not undo this
            state.extras?.ramp = ramp
            dev.setExtras([(Reg.extras, extrasPayload(fuse: fuse, ramp: ramp))])
        }
    }

    /// The limits a preset carries; 0 — none. n = 1...6
    public func setPresetLimits(_ n: Int, ovp: Double, ocp: Double) throws {
        try q.sync {
            let (dev, _) = try extras()
            guard (1...6).contains(n), (0...30).contains(ovp), (0...5.1).contains(ocp) else { throw EngineError.limit }
            dev.setExtras([(Reg.cell, cellPayload(n, ovp: ovp, ocp: ocp))])
        }
    }

    public func saveProgram(_ p: StepProgram) throws {
        try q.sync {
            let (dev, _) = try extras()
            guard p.valid else { throw EngineError.badProgram }
            dev.setExtras([(Reg.program, programPayload(p))])
        }
    }

    /// Writes the program and runs it on the device. It goes on without the app.
    public func startProgram(_ p: StepProgram) throws {
        try q.sync {
            _ = try extras()
            let dev = try manual()
            if let prot = state.protection, !prot.isEmpty { throw EngineError.protection(prot) }
            guard !state.outputOn else { throw EngineError.outputOn }
            guard let v = state.setVoltage, let i = state.setCurrent else { throw EngineError.notConnected }
            let top = p.top(setpoint: v)
            guard p.valid, top > 0 else { throw EngineError.badProgram }
            try check(v: top, i: i)
            raiseOvp(dev, for: top)
            dev.setExtras([(Reg.program, programPayload(p)), (Reg.run, [1])])
        }
    }

    public func stopProgram() { q.sync { if programRunning { dev?.setOutput(false) } } }

    // ---- charging ------------------------------------------------------------

    /// OVP/OCP to write before a charge. Too high — no safeguard; too low (left over from a
    /// previous charge) — it trips at once. In CC the device itself holds the current,
    /// the 0.2 A margin covers measurement noise.
    /// None when the device runs the charge: it sets its own for that time.
    public func chargeGuards(v: Double, i: Double) -> [ChargeGuard] { q.sync { state.charge == nil ? guards(v, i) : [] } }

    private func guards(_ v: Double, _ i: Double) -> [ChargeGuard] {
        var g: [ChargeGuard] = []
        if let ovp = state.ovp, ovp > v + 1.0 || ovp < v + 0.2 {
            g.append(ChargeGuard(reg: Reg.ovp, value: v + 0.3, old: ovp))
        }
        if let ocp = state.ocp, ocp > i + 0.5 || ocp < i + 0.1 {
            g.append(ChargeGuard(reg: Reg.ocp, value: i + 0.2, old: ocp))
        }
        return g
    }

    /// The protections as they were before a charge wrote its own (key — register number).
    /// Kept in UserDefaults so that they are restored even after an app restart.
    private var protBackup: [String: Double] {
        get { defaults.dictionary(forKey: "protBackup") as? [String: Double] ?? [:] }
        set { defaults.set(newValue, forKey: "protBackup") }
    }

    /// Puts the pre-charge protections back. Waits for a dump with the output off: after a
    /// crash or a lost link the device may still be charging, and then the guards must stay.
    private func restoreProtections() {
        guard let dev, !charging, !programRunning, !state.outputOn else { return }
        let b = protBackup
        guard !b.isEmpty else { return }
        protBackup = [:]
        for (key, v) in b { if let reg = UInt8(key) { dev.set(reg, v) } }
        if let ovp = b[String(Reg.ovp)] { state.ovp = ovp }
    }

    /// guards: write `chargeGuards` first (the client asks the user).
    public func startCharge(_ p: ChargeParams, guards writeGuards: Bool) throws {
        try q.sync {
            let dev = try manual()
            if let prot = state.protection, !prot.isEmpty { throw EngineError.protection(prot) }
            try check(v: p.v, i: p.i)
            if state.charge != nil {   // the device charges and stops by itself, with or without us
                guard let b = chargePayload(p) else { throw EngineError.limit }
                chargeAsked = monotonic()
                return dev.setExtras([(Reg.charge, b)])
            }
            if let fuse = state.extras?.fuse, fuse > 0 { throw EngineError.fuseOn }
            if writeGuards {
                var backup = protBackup
                for g in guards(p.v, p.i) {
                    // on a repeated charge do not overwrite the original value with a charging one
                    if backup[String(g.reg)] == nil { backup[String(g.reg)] = g.old }
                    dev.set(g.reg, g.value)
                }
                protBackup = backup
            }
            // The auto-stop watches every reading, and those come twice a second only into a
            // standing session: for the length of the charge the panel is locked whatever the setting.
            dev.setPanelFree(false)
            // The auto-stop is in software: keep the system from putting the Mac or the app (App Nap) to sleep.
            activity = ProcessInfo.processInfo.beginActivity(
                options: [.userInitiated, .idleSystemSleepDisabled], reason: "Заряд АКБ")
            charger.start(dev: dev, meteringOn: state.meteringOn, v: p.v, i: p.i, cutoff: p.cutoff,
                          maxMin: p.maxMin, maxMah: p.maxMah)
        }
    }

    public func stopCharge() { q.sync { stopCharge(L("Остановлено пользователем")) } }

    /// A stop somebody asked for: reported with byUser, so that clients do not raise an alarm.
    private func stopCharge(_ msg: String) {
        if !charger.active, charging, let dev {
            if chargeAsked != nil { chargeAsked = -1e9 }   // the start may have been dropped: the next answer settles it
            dev.setOutput(false)
            return dev.refresh(extras: true)
        }
        guard charger.active else { return }
        userStop = true
        charger.stop(msg, ok: false)
        userStop = false
    }
}
