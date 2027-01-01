// SPDX-License-Identifier: GPL-3.0-or-later
import DPSBridgeKit
import XCTest
@testable import DPS150Kit

final class KitTests: XCTestCase {
    func testKnownFrames() {
        XCTAssertEqual(frameSet(Reg.brightness, byte: 12), [0xF1, 0xB1, 0xD6, 0x01, 0x0C, 0xE3])
        XCTAssertEqual(frameSet(Reg.volume, byte: 9), [0xF1, 0xB1, 0xD7, 0x01, 0x09, 0xE1])
        XCTAssertEqual(frameSession(true), [0xF1, 0xC1, 0x00, 0x01, 0x01, 0x02])
        XCTAssertEqual(frameSession(false), [0xF1, 0xC1, 0x00, 0x01, 0x00, 0x01])
        XCTAssertEqual(frameBaud(), [0xF1, 0xB0, 0x00, 0x01, 0x05, 0x06])
    }

    func testParseModelNameAndResync() {
        let raw: [UInt8] = [0xF0, 0xA1, 0xDE, 0x07] + Array("DPS-150".utf8) + [0x8F]
        let p = FrameParser()
        var frames = p.feed([0x00, 0x13, 0xF0] + raw[..<5])   // garbage + an incomplete frame
        frames += p.feed(Array(raw[5...]))
        XCTAssertEqual(frames.count, 1)
        var s = DeviceState()
        XCTAssertNotNil(apply(frames[0], to: &s))
        XCTAssertEqual(s.model, "DPS-150")
    }

    func testMeasurementRoundtripAndBadChecksum() {
        var raw = buildFrame(Cmd.get, Reg.measurement, f32Bytes(4.2) + f32Bytes(0.5) + f32Bytes(2.1),
                             header: headerRX)
        var s = DeviceState()
        XCTAssertEqual(apply(FrameParser().feed(raw)[0], to: &s), .measurement)
        XCTAssertEqual(s.outVoltage!, 4.2, accuracy: 1e-6)
        XCTAssertEqual(s.outCurrent!, 0.5, accuracy: 1e-6)
        raw[raw.count - 1] ^= 0xFF
        let p = FrameParser()
        XCTAssertEqual(p.feed(raw), [])
        XCTAssertEqual(p.badChecksums, 1)
    }

    func testClientAgainstEmulator() throws {
        let fake = FakeDPS150()
        let lock = NSLock()
        var state = DeviceState()
        func s() -> DeviceState { lock.withLock { state } }
        let d = Device(fd: fake.clientFD,
                           onFrame: { f in lock.withLock { _ = apply(f, to: &state) } },
                           onError: { XCTFail($0) })
        Thread.sleep(forTimeInterval: 1.0)
        XCTAssertEqual(s().model, "DPS-150")
        XCTAssertEqual(s().presets.count, 6)
        d.setVoltage(4.2); d.setCurrent(0.3); d.setOutput(true)
        Thread.sleep(forTimeInterval: 1.5)
        XCTAssertTrue(s().outputOn)
        XCTAssertEqual(s().setVoltage!, 4.2, accuracy: 1e-4)
        XCTAssertEqual(s().outCurrent!, 0.3, accuracy: 1e-3)
        XCTAssertEqual(s().mode, "CC")
        d.setPreset(2, v: 7.5, a: 0.25)
        Thread.sleep(forTimeInterval: 0.5)
        XCTAssertEqual(s().presets[1].v, 7.5, accuracy: 1e-4)
        d.setOutput(false)
        d.close()   // must flush the queue before closing
        XCTAssertFalse(fake.outputOn)
        fake.close()
    }

    /// Runs ChargeController against the emulator on the main thread, as the app does.
    /// `tamper` lets a test feed the controller a distorted state.
    private func runCharge(speedup: Double, timeout: Double, maxMah: Double? = nil,
                           tamper: @escaping (inout DeviceState, Double) -> Void = { _, _ in })
        throws -> (msg: String, ok: Bool, outputOn: Bool) {
        let fake = FakeDPS150(speedup: speedup)
        let charger = ChargeController()
        var state = DeviceState()
        var result: (String, Bool)?
        let done = expectation(description: "finished")
        charger.onFinished = { result = ($0, $1); done.fulfill() }
        let t0 = monotonic()
        let d = Device(fd: fake.clientFD, onFrame: { f in
            DispatchQueue.main.async {
                guard let kind = apply(f, to: &state) else { return }
                var s = state
                tamper(&s, monotonic() - t0)
                charger.onUpdate(s, kind)
            }
        }, onError: { XCTFail($0) })
        charger.start(dev: d, meteringOn: false, v: 4.2, i: 0.4, cutoff: 0.08, maxMin: 240, maxMah: maxMah)
        wait(for: [done], timeout: timeout)
        d.close()
        let on = fake.outputOn
        fake.close()
        return (result!.0, result!.1, on)
    }

    func testFullChargeCycleStopsOnTaper() throws {
        let r = try runCharge(speedup: 1500, timeout: 60)
        XCTAssertTrue(r.ok, r.msg)
        XCTAssertTrue(r.msg.hasPrefix("Заряжено"), r.msg)
        XCTAssertFalse(r.outputOn, "после заряда выход должен быть выключен")
    }

    func testCapacityLimitStop() throws {
        let r = try runCharge(speedup: 1500, timeout: 30, maxMah: 100)
        XCTAssertTrue(r.ok, r.msg)
        XCTAssertTrue(r.msg.contains("стоп по ёмкости"), r.msg)
        XCTAssertFalse(r.outputOn)
    }

    func testOvervoltageEmergencyStop() throws {
        let r = try runCharge(speedup: 1, timeout: 10) { s, el in
            if el > 3 { s.outVoltage = 4.4 }
        }
        XCTAssertFalse(r.ok)
        XCTAssertTrue(r.msg.contains("аварийный стоп"), r.msg)
        XCTAssertFalse(r.outputOn)
    }

    func testProtectionEmergencyStop() throws {
        let r = try runCharge(speedup: 1, timeout: 10) { s, el in
            if el > 3 { s.protection = "OVP" }
        }
        XCTAssertFalse(r.ok)
        XCTAssertTrue(r.msg.contains("защита OVP"), r.msg)
        XCTAssertFalse(r.outputOn)
    }

    // ---- Engine ----------------------------------------------------------------

    /// An engine on the emulator with its own UserDefaults (limits and protBackup are stored there).
    private func makeEngine(speedup: Double = 60, fw: String = "0.8.0") -> (Engine, FakeDPS150, UserDefaults) {
        let suite = "dps150.tests.\(UUID().uuidString)"
        let defaults = UserDefaults(suiteName: suite)!
        addTeardownBlock { defaults.removePersistentDomain(forName: suite) }
        let fake = FakeDPS150(speedup: speedup, fw: fw)
        let e = Engine(defaults: defaults)
        e.connect(emulator: fake)
        return (e, fake, defaults)
    }

    private func waitUntil(_ timeout: Double, _ what: String, _ cond: () -> Bool) {
        let end = monotonic() + timeout
        while !cond() && monotonic() < end { Thread.sleep(forTimeInterval: 0.01) }
        XCTAssertTrue(cond(), what)
    }

    func testEngineCommandsLimitsEstop() throws {
        let (e, fake, _) = makeEngine()
        XCTAssertThrowsError(try Engine().set(v: 1)) { XCTAssertEqual($0 as? EngineError, .notConnected) }
        waitUntil(2, "dump") { e.snapshot.presets.count == 6 }

        e.limits = Limits(vmax: 5, imax: 1)
        XCTAssertThrowsError(try e.set(v: 6)) { XCTAssertEqual($0 as? EngineError, .limit) }
        XCTAssertThrowsError(try e.set(i: 1.5)) { XCTAssertEqual($0 as? EngineError, .limit) }
        XCTAssertThrowsError(try e.startCharge(ChargeParams(v: 8.4, i: 0.4, cutoff: 0.08, maxMin: 10), guards: false)) {
            XCTAssertEqual($0 as? EngineError, .limit)
        }
        try e.set(v: 4.2, i: 0.3)
        try e.setOutput(true)
        waitUntil(2, "output on") { fake.outputOn && e.snapshot.setVoltage == Double(Float(4.2)) }

        // a setpoint above a limit set later must not be switched on
        try e.setOutput(false)
        e.limits = Limits(vmax: 4)
        waitUntil(2, "output off") { !e.snapshot.outputOn }
        XCTAssertThrowsError(try e.setOutput(true)) { XCTAssertEqual($0 as? EngineError, .limit) }
        e.limits = Limits()
        try e.setOutput(true)
        waitUntil(2, "output on again") { fake.outputOn }

        // estop: a pile of queued commands (each waits 50 ms) must not delay it
        for k in 0..<20 { try e.set(v: 4.0 + Double(k) / 100) }
        let t = monotonic()
        e.estop()
        waitUntil(0.2, "estop within 200 ms") { !fake.outputOn }
        XCTAssertLessThan(monotonic() - t, 0.2)
        e.estop()   // idempotent
        e.disconnect()
        XCTAssertFalse(e.isConnected)
    }

    /// With the panel left to the user the session is opened only around each exchange; the
    /// device must still be read, obey commands, and take an emergency stop.
    func testPanelFreeStillReadsAndCommands() throws {
        let (e, fake, defaults) = makeEngine()
        waitUntil(2, "dump") { e.snapshot.presets.count == 6 }
        // switched over while connected…
        e.panelFree = true
        XCTAssertTrue(defaults.bool(forKey: "panelFree"))
        try e.set(v: 3.3, i: 0.2)
        try e.setOutput(true)
        waitUntil(3, "output on, panel free") { fake.outputOn && e.snapshot.setVoltage == Double(Float(3.3)) }
        e.estop()
        waitUntil(3, "estop, panel free") { !fake.outputOn }
        // …and from the start of a connection
        e.disconnect()
        e.connect(emulator: FakeDPS150())
        waitUntil(3, "dump, panel free from the start") { e.snapshot.presets.count == 6 }
        e.panelFree = false
        try e.set(v: 5)
        waitUntil(3, "back to a standing session") { e.snapshot.setVoltage == Double(Float(5)) }
    }

    func testEngineChargeBusyAndEstop() throws {
        let (e, fake, defaults) = makeEngine(speedup: 1500, fw: "V1.3")
        var finished: [(String, Bool)] = []
        let lock = NSLock()
        e.subscribe(on: .global()) { if case .chargeFinished(let m, let ok, _) = $0 { lock.withLock { finished.append((m, ok)) } } }
        waitUntil(2, "dump") { e.snapshot.ovp != nil }

        let p = ChargeParams(v: 4.2, i: 0.4, cutoff: 0.08, maxMin: 240)
        XCTAssertEqual(e.chargeGuards(v: 4.2, i: 0.4).map(\.reg), [Reg.ovp, Reg.ocp])
        try e.startCharge(p, guards: true)
        XCTAssertTrue(e.isCharging)
        XCTAssertThrowsError(try e.set(v: 5)) { XCTAssertEqual($0 as? EngineError, .busy) }
        XCTAssertThrowsError(try e.setOutput(true)) { XCTAssertEqual($0 as? EngineError, .busy) }
        XCTAssertThrowsError(try e.setMetering(false)) { XCTAssertEqual($0 as? EngineError, .busy) }
        XCTAssertThrowsError(try e.startCharge(p, guards: false)) { XCTAssertEqual($0 as? EngineError, .busy) }

        // estop right away: the queued "output on" of the charge start must be dropped
        e.estop()
        XCTAssertFalse(e.isCharging)
        Thread.sleep(forTimeInterval: 1.0)
        XCTAssertFalse(fake.outputOn, "после estop выход не должен включиться")
        XCTAssertEqual(lock.withLock { finished.map(\.1) }, [false])

        // the pre-charge protections come back by themselves
        waitUntil(5, "protections restored") { fake.protection(Reg.ovp) == 31 && abs(fake.protection(Reg.ocp) - 5.2) < 0.001 }
        XCTAssertEqual(defaults.dictionary(forKey: "protBackup")?.count, 0)

        // and a full charge through the engine still ends on the taper
        try e.startCharge(p, guards: false)
        waitUntil(60, "charge finished") { lock.withLock { finished.count == 2 } }
        XCTAssertTrue(lock.withLock { finished[1].1 }, lock.withLock { finished[1].0 })
        XCTAssertFalse(fake.outputOn)
        e.disconnect()
    }

    /// OVP follows a voltage set by hand upwards, never downwards, and stays put during a charge.
    func testOvpFollowsManualVoltage() throws {
        let (e, fake, _) = makeEngine(speedup: 1, fw: "V1.3")
        waitUntil(2, "dump") { e.snapshot.ovp != nil }
        try e.setProtection(Reg.ovp, 4.5)   // left over from a charge
        waitUntil(2, "low OVP") { e.snapshot.ovp == 4.5 }
        try e.set(v: 12)
        try e.set(v: 5)                     // right behind it: the raised OVP must not drop
        waitUntil(2, "raised") { fake.protection(Reg.ovp) == 13 }
        Thread.sleep(forTimeInterval: 0.5)
        XCTAssertEqual(fake.protection(Reg.ovp), 13)
        XCTAssertEqual(e.snapshot.setVoltage, 5)

        try e.setProtection(Reg.ovp, 4.5)
        waitUntil(2, "low OVP again") { e.snapshot.ovp == 4.5 }
        try e.setOutput(true)               // the setpoint was already there
        waitUntil(2, "output on") { fake.outputOn }
        XCTAssertEqual(fake.protection(Reg.ovp), 6)
        try e.set(v: 30)
        waitUntil(2, "set 30") { e.snapshot.setVoltage == 30 }
        XCTAssertEqual(fake.protection(Reg.ovp), 30)
        try e.setOutput(false)

        try e.startCharge(ChargeParams(v: 4.2, i: 0.4, cutoff: 0.08, maxMin: 240), guards: true)
        waitUntil(3, "charging") { fake.outputOn && e.snapshot.setVoltage == Double(Float(4.2)) }
        XCTAssertThrowsError(try e.set(v: 12))
        Thread.sleep(forTimeInterval: 2.5)  // a dump or two
        XCTAssertEqual(fake.protection(Reg.ovp), 4.5, accuracy: 0.001)
        e.stopCharge()
        waitUntil(5, "restored") { fake.protection(Reg.ovp) == 30 }
        XCTAssertFalse(fake.outputOn)
        e.disconnect()
    }

    func testProtectionsWaitForOutputOff() throws {
        let (e, fake, defaults) = makeEngine(speedup: 1)
        waitUntil(2, "dump") { e.snapshot.ovp != nil }
        try e.setProtection(Reg.ovp, 4.5)
        try e.set(v: 4.2)
        try e.setOutput(true)
        waitUntil(2, "output on") { e.snapshot.outputOn }
        defaults.set([String(Reg.ovp): 31.0], forKey: "protBackup")   // as after a crash mid-charge
        Thread.sleep(forTimeInterval: 2.5)
        XCTAssertEqual(fake.protection(Reg.ovp), 4.5)
        try e.setOutput(false)
        waitUntil(5, "restored") { fake.protection(Reg.ovp) == 31 }
        e.disconnect()
    }

    // ---- functions of our own firmware -----------------------------------------

    func testProgramPayload() {
        var p = StepProgram()
        p.steps = [.init(v: 12.34, s: 1.5), .init(v: 0, s: 6000)]
        p.times = 300
        let b = programPayload(p)
        XCTAssertEqual(b.count, 44)   // prog_set_t in firmware/app/core/config.h
        XCTAssertEqual(Array(b[..<20]), [0, 0, 0, 0, 0x2C, 1, 100, 0, 10, 0, 10, 0, 0xD2, 4, 15, 0, 0, 0, 0x60, 0xEA])
        XCTAssertEqual(parseProgram(b, 0), p)
        XCTAssertTrue(p.valid)
        p.steps[0].s = 0
        XCTAssertFalse(p.valid)
        p.steps[0] = .init(v: .nan, s: 1)
        XCTAssertFalse(p.valid)
    }

    func testFirmwareFunctionsOnTheEmulator() throws {
        for fw in ["0.6.0", "0.8.0"] {
            let (e, _, _) = makeEngine(fw: fw)
            try exerciseFirmwareFunctions(e)
        }
    }

    /// The same against the real firmware code run on this computer:
    ///   cd firmware/app && make build/sim && build/sim ../third_party/opendps150/dps-core/testdata/stock_settings_page.bin 4
    ///   DPS_SIM=<the port it prints> swift test --filter testFirmwareFunctionsOnTheSimulator
    func testFirmwareFunctionsOnTheSimulator() throws {
        guard let port = ProcessInfo.processInfo.environment["DPS_SIM"] else { throw XCTSkip("DPS_SIM is not set") }
        let suite = "dps150.tests.\(UUID().uuidString)"
        let defaults = UserDefaults(suiteName: suite)!
        addTeardownBlock { defaults.removePersistentDomain(forName: suite) }
        let e = Engine(defaults: defaults)
        try e.connect(port: port)
        try exerciseFirmwareFunctions(e)
    }

    // ---- the charge run by the device ------------------------------------------

    private func chargeLog(_ e: Engine) -> () -> [String] {
        let lock = NSLock()
        var log: [String] = []
        e.subscribe(on: .global()) { ev in
            lock.withLock {
                switch ev {
                case .chargeFinished(let msg, let ok, let byUser): log.append("\(ok) \(byUser) \(msg)")
                case .lost(_, let wasCharging): log.append("lost \(wasCharging)")
                default: break
                }
            }
        }
        return { lock.withLock { log } }
    }

    func testDeviceRunsTheCharge() throws {
        let (e, fake, _) = makeEngine(speedup: 1500)
        let log = chargeLog(e)
        waitUntil(4, "the function is found") { e.snapshot.charge != nil && e.snapshot.ovp != nil }
        XCTAssertEqual(e.chargeGuards(v: 4.2, i: 0.4), [])
        var p = ChargeParams(v: 4.2, i: 0.4, cutoff: 0.08, maxMin: 240)
        e.limits = Limits(vmax: 4)
        XCTAssertThrowsError(try e.startCharge(p, guards: false)) { XCTAssertEqual($0 as? EngineError, .limit) }
        e.limits = Limits()
        p.maxMah = 1e300   // from the network
        XCTAssertThrowsError(try e.startCharge(p, guards: false)) { XCTAssertEqual($0 as? EngineError, .limit) }
        p.maxMah = nil

        try e.startCharge(p, guards: false)
        XCTAssertTrue(e.isCharging)
        XCTAssertFalse(e.chargeNeedsApp)
        XCTAssertThrowsError(try e.set(v: 5)) { XCTAssertEqual($0 as? EngineError, .busy) }
        XCTAssertThrowsError(try e.startCharge(p, guards: false)) { XCTAssertEqual($0 as? EngineError, .busy) }
        waitUntil(3, "charging") { e.snapshot.charge?.running == true && fake.outputOn }
        XCTAssertEqual(fake.protection(Reg.ovp), 31)
        waitUntil(40, "finished") { log().count == 1 }
        XCTAssertTrue(log()[0].hasPrefix("true false Заряжено"), log()[0])
        XCTAssertFalse(fake.outputOn)
        XCTAssertFalse(e.isCharging)

        // stop by capacity; the cell is nearly full, so below its voltage the device refuses
        p.v = 3.5
        try e.startCharge(p, guards: false)
        waitUntil(3, "refused") { log().count == 2 }
        XCTAssertTrue(log()[1].hasPrefix("false true Заряд не начат"), log()[1])
        XCTAssertFalse(e.isCharging)
        e.disconnect()
    }

    /// Whatever becomes of the start, a stop right behind it leaves the output off.
    func testStopRightAfterTheStart() throws {
        for estop in [true, false] {
            let (e, fake, _) = makeEngine(speedup: 1)
            let log = chargeLog(e)
            waitUntil(4, "the function is found") { e.snapshot.charge != nil && e.snapshot.ovp != nil }
            try e.startCharge(ChargeParams(v: 4.2, i: 0.4, cutoff: 0.08, maxMin: 240), guards: false)
            if estop { e.estop() } else { e.stopCharge() }
            waitUntil(4, "stopped") { !e.isCharging }
            Thread.sleep(forTimeInterval: 1)
            XCTAssertFalse(fake.outputOn)
            XCTAssertTrue(log().last?.hasPrefix("false true") == true, "\(log())")
            e.disconnect()
        }
    }

    /// Closing the app does not stop it.
    func testDeviceChargeOutlivesTheConnection() throws {
        let (e, fake, _) = makeEngine(speedup: 1)
        let log = chargeLog(e)
        waitUntil(4, "the function is found") { e.snapshot.charge != nil }
        try e.startCharge(ChargeParams(v: 4.2, i: 0.4, cutoff: 0.08, maxMin: 240), guards: false)
        waitUntil(3, "charging") { e.snapshot.charge?.running == true }
        e.disconnect()
        XCTAssertTrue(fake.outputOn)
        XCTAssertEqual(log(), [])
    }

    /// The real firmware, see testFirmwareFunctionsOnTheSimulator. The load is a resistor of 15 Ω.
    func testDeviceChargeOnTheSimulator() throws {
        guard let port = ProcessInfo.processInfo.environment["DPS_SIM_CHARGE"] else { throw XCTSkip("DPS_SIM_CHARGE is not set") }
        let e = Engine(defaults: UserDefaults(suiteName: "dps150.tests.charge")!)
        let log = chargeLog(e)
        try e.connect(port: port)
        waitUntil(4, "the function is found") { e.snapshot.charge != nil && e.snapshot.setVoltage != nil }
        var p = ChargeParams(v: 4.2, i: 1, cutoff: 0.05, maxMin: 240)
        try e.startCharge(p, guards: false)
        waitUntil(3, "charging") { e.snapshot.charge?.running == true && e.snapshot.outputOn }
        XCTAssertEqual(e.snapshot.charge?.v, 4.2)
        e.disconnect()                      // the app is closed
        Thread.sleep(forTimeInterval: 2)
        try e.connect(port: port)
        waitUntil(4, "still charging") { e.snapshot.charge?.running == true && e.snapshot.charge!.elapsed > 2 && e.snapshot.outputOn }
        XCTAssertTrue(e.isCharging)
        XCTAssertThrowsError(try e.set(v: 12)) { XCTAssertEqual($0 as? EngineError, .busy) }
        e.stopCharge()
        waitUntil(3, "stopped") { log().count == 1 && !e.snapshot.outputOn }
        XCTAssertTrue(log()[0].hasPrefix("false true"), log()[0])
        p.cutoff = 0.5                      // the 0.28 A into the resistor are below it
        try e.startCharge(p, guards: false)
        waitUntil(16, "finished") { log().count == 2 }
        XCTAssertTrue(log()[1].hasPrefix("true false Заряжено"), log()[1])
        p.v = 29
        try e.startCharge(p, guards: false)
        waitUntil(3, "refused") { log().count == 3 }
        XCTAssertTrue(log()[2].contains("входного напряжения"), log()[2])
        XCTAssertFalse(e.snapshot.outputOn)
        e.disconnect()
    }

    private func firmware(_ n: Int = 9000) -> [UInt8] {
        var b = (0..<n).map { UInt8(truncatingIfNeeded: $0 &* 31 >> 3) }
        func put(_ at: Int, _ v: UInt32) { for i in 0..<4 { b[at + i] = UInt8(truncatingIfNeeded: v >> (8 * UInt32(i))) } }
        put(0, 0x2000_7FF0); put(4, 0x0800_7C01); put(28, 0x3035_3144); put(32, 0x0800_7800 + 100)
        b.replaceSubrange(100..<106, with: Array("0.7.0\0".utf8))
        return b
    }

    func testNewerFirmware() {
        let tags = ["v1.0.4", "firmware-v0.9.0", "firmware-v0.10.0", "v2.0.0", "firmware-v0.8.0"]
        XCTAssertEqual(newerFirmware(tags: tags, than: "0.8.0"), "firmware-v0.10.0")
        XCTAssertNil(newerFirmware(tags: tags, than: "0.10.0"))
        XCTAssertNil(newerFirmware(tags: tags, than: "0.11.0"))
        XCTAssertNil(newerFirmware(tags: ["v1.0.4"], than: "0.7.0"))
        XCTAssertEqual(["0.6.0", "0.7.0", "0.10.0", "V1.3", ""].map(firmwareHasUpdater), [false, true, true, false, false])
    }

    func testFirmwareImage() {
        XCTAssertEqual(crc32(Array("123456789".utf8)), 0xCBF4_3926)
        let good = firmware()
        XCTAssertEqual(FirmwareImage(Data(good))?.version, "0.7.0")
        for at in [0, 3, 4, 7, 28, 30, 35] {   // stack, entry, mark of the model, address of the version
            var b = good
            b[at] ^= 0x41
            XCTAssertNil(FirmwareImage(Data(b)), "byte \(at)")
        }
        XCTAssertNil(FirmwareImage(Data()))
        XCTAssertNil(FirmwareImage(Data(good[..<2048])))
        XCTAssertNil(FirmwareImage(Data(firmware(FirmwareImage.room + 1))))
        XCTAssertNotNil(FirmwareImage(Data(firmware(FirmwareImage.room))))
        // a file built by the firmware's Makefile
        if let f = ProcessInfo.processInfo.environment["DPS_BIN"] {
            XCTAssertEqual(FirmwareImage(try! Data(contentsOf: URL(fileURLWithPath: f)))?.version, "0.7.0")
        }
    }

    func testFirmwareUpdateWithoutADevice() {
        let image = FirmwareImage(Data(firmware()))!
        XCTAssertThrowsError(try installFirmware(image, port: "/dev/cu.nothing-here") { _ in }) {
            XCTAssertEqual($0 as? FirmwareUpdateError, .noAnswer)
        }
    }

    /// Against the updater's own code: as above, the simulator with a third argument, the file it writes
    /// what it was sent into:  ... DPS_SIM=<port> DPS_OUT=<file> DPS_BIN=<firmware/app/build/DPS-150.bin>
    func testFirmwareUpdateOnTheSimulator() throws {
        let env = ProcessInfo.processInfo.environment
        guard let port = env["DPS_SIM"], let out = env["DPS_OUT"], let bin = env["DPS_BIN"] else { throw XCTSkip("DPS_SIM, DPS_OUT or DPS_BIN is not set") }
        let data = try Data(contentsOf: URL(fileURLWithPath: bin))
        let image = try XCTUnwrap(FirmwareImage(data))
        let e = Engine(defaults: UserDefaults(suiteName: "dps150.tests.update")!)
        try e.connect(port: port)
        waitUntil(4, "connected") { e.snapshot.fwVersion == "0.8.0" && e.snapshot.setVoltage != nil }
        try e.set(v: 5, i: 1)
        try e.setOutput(true)
        waitUntil(3, "output on") { e.snapshot.outputOn }
        e.disconnect()
        XCTAssertThrowsError(try installFirmware(image, port: port) { _ in }) { XCTAssertEqual($0 as? FirmwareUpdateError, .busy) }
        try e.connect(port: port)
        waitUntil(4, "connected again") { e.snapshot.setVoltage != nil }
        try e.setOutput(false)
        waitUntil(3, "output off") { !e.snapshot.outputOn }
        e.disconnect()
        var last = 0.0
        try installFirmware(image, port: port) { XCTAssertGreaterThan($0, last); last = $0 }
        XCTAssertEqual(last, 1)
        XCTAssertEqual(try Data(contentsOf: URL(fileURLWithPath: out)), data)

        // the updater is running already, as after a cable pulled out in the middle
        try Data().write(to: URL(fileURLWithPath: out))
        let fd = try openSerial(port)
        let start = buildFrame(Cmd.set, Reg.update, Array("UPD1".utf8))
        XCTAssertEqual(write(fd, start, start.count), start.count)
        Thread.sleep(forTimeInterval: 0.5)
        close(fd)
        try installFirmware(image, port: port) { _ in }
        XCTAssertEqual(try Data(contentsOf: URL(fileURLWithPath: out)), data)
    }

    private func exerciseFirmwareFunctions(_ e: Engine) throws {
        let lock = NSLock()
        var log: [String] = []
        func logged() -> [String] { lock.withLock { log } }
        e.subscribe(on: .global()) { ev in
            lock.withLock {
                switch ev {
                case .programFinished(_, let ok, let byUser): log.append("finished \(ok) \(byUser)")
                case .fuse: log.append("fuse")
                default: break
                }
            }
        }
        waitUntil(4, "the functions are found") { e.snapshot.extras != nil && e.snapshot.setVoltage != nil }
        try e.setOutput(false)
        try e.set(v: 5, i: 1)
        try e.setOutputBehaviour(fuse: 0, ramp: 0)

        // settings; the second change must not undo the first
        try e.setOutputBehaviour(fuse: 500)
        try e.setOutputBehaviour(ramp: 1000)
        XCTAssertThrowsError(try e.setOutputBehaviour(fuse: 123))
        try e.setPresetLimits(3, ovp: 12.5, ocp: 1.25)
        waitUntil(4, "written") {
            let x = e.snapshot.extras!
            return x.fuse == 500 && x.ramp == 1000 && x.cells[2] == [12.5, 1.25] && e.snapshot.setCurrent == 1
        }
        if e.snapshot.charge == nil {   // the charge of the device is not ended by the fuse
            XCTAssertThrowsError(try e.startCharge(ChargeParams(v: 4.2, i: 0.4, cutoff: 0.08, maxMin: 10), guards: false)) {
                XCTAssertEqual($0 as? EngineError, .fuseOn)
            }
        }

        // a preset brings its limits along
        try e.savePreset(3, v: 9, i: 0.5)
        waitUntil(4, "preset") { e.snapshot.presets[2] == (9, 0.5) }
        try e.applyPreset(3)
        waitUntil(4, "preset with its limits") {
            let s = e.snapshot
            return s.setVoltage == 9 && s.setCurrent == 0.5 && s.ovp == 12.5 && s.ocp == 1.25
        }

        // the fuse
        try e.setOutputBehaviour(fuse: 200, ramp: 0)
        try e.set(v: 5, i: 0.5)
        try e.setOutput(true)
        waitUntil(5, "the fuse has blown") { logged() == ["fuse"] && !e.snapshot.outputOn }
        try e.setOutputBehaviour(fuse: 0)
        try e.set(i: 3)
        waitUntil(4, "fuse off") { e.snapshot.extras?.fuse == 0 && e.snapshot.setCurrent == 3 }

        // a program: refused above a soft limit, runs to its end, leaves the setpoint alone
        var p = StepProgram()
        XCTAssertThrowsError(try e.startProgram(p)) { XCTAssertEqual($0 as? EngineError, .badProgram) }
        p.steps = [.init(v: 3, s: 1), .init(v: 0, s: 1), .init(v: 7, s: 1)]
        e.limits = Limits(vmax: 6)
        XCTAssertThrowsError(try e.startProgram(p)) { XCTAssertEqual($0 as? EngineError, .limit) }
        e.limits = Limits()
        try e.startProgram(p)
        waitUntil(3, "running") { e.snapshot.run?.running == true && e.snapshot.outputOn }
        waitUntil(2, "written") { e.snapshot.extras?.program.steps.count == 3 }
        XCTAssertThrowsError(try e.set(v: 1)) { XCTAssertEqual($0 as? EngineError, .busy) }
        XCTAssertThrowsError(try e.setOutput(true)) { XCTAssertEqual($0 as? EngineError, .busy) }
        XCTAssertThrowsError(try e.startCharge(ChargeParams(v: 4.2, i: 0.4, cutoff: 0.08, maxMin: 10), guards: false)) {
            XCTAssertEqual($0 as? EngineError, .busy)
        }
        waitUntil(4, "pause") { e.snapshot.run?.step == 1 && !e.snapshot.outputOn }
        waitUntil(4, "last step") { e.snapshot.run?.step == 2 && e.snapshot.outputOn }
        waitUntil(6, "finished") { logged() == ["fuse", "finished true false"] }
        waitUntil(3, "output off, the setpoint is back") { !e.snapshot.outputOn && e.snapshot.setVoltage == 5 }

        // endless cycles; an emergency stop in the pause: the output must not come back
        p.cycles = true
        p.cycleTimes = 0
        p.on = 0.5
        p.off = 1.5
        try e.startProgram(p)
        waitUntil(5, "pause of a cycle") { e.snapshot.run?.running == true && e.snapshot.run?.live == false && !e.snapshot.outputOn }
        e.estop()
        waitUntil(3, "stopped") { logged().last == "finished false true" }
        Thread.sleep(forTimeInterval: 2.5)
        XCTAssertFalse(e.snapshot.outputOn)
        XCTAssertEqual(logged().count, 3)

        // the device itself refuses what its input cannot give
        p.cycles = false
        p.steps = [.init(v: 29, s: 1)]
        try e.startProgram(p)
        waitUntil(3, "refused") { logged().count == 4 }
        XCTAssertFalse(e.snapshot.outputOn)
        e.disconnect()
    }

    /// The factory firmware, and ours before 0.6.0: nothing is offered, everything else works.
    func testOtherFirmwareHasNoFunctions() throws {
        for fw in ["V1.3", "0.5.0"] {
            let e = Engine(defaults: UserDefaults(suiteName: "dps150.tests.other")!)
            e.connect(emulator: FakeDPS150(fw: fw))
            waitUntil(2, "dump") { e.snapshot.presets.count == 6 && e.snapshot.fwVersion == fw }
            XCTAssertNil(e.snapshot.extras)
            XCTAssertThrowsError(try e.setOutputBehaviour(fuse: 200)) { XCTAssertEqual($0 as? EngineError, .unsupported) }
            XCTAssertThrowsError(try e.startProgram(StepProgram())) { XCTAssertEqual($0 as? EngineError, .unsupported) }
            try e.applyPreset(3)
            waitUntil(2, "preset") { e.snapshot.setVoltage == 9 }
            e.disconnect()
        }
    }

    func testEngineLinkLossAbortsCharge() throws {
        let (e, fake, _) = makeEngine(speedup: 1, fw: "V1.3")
        let lost = expectation(description: "lost")
        var events: [String] = []
        e.subscribe {
            switch $0 {
            case .chargeFinished(_, let ok, let byUser): events.append("finished \(ok) \(byUser)")
            case .closed: events.append("closed")
            case .lost(_, let wasCharging): events.append("lost \(wasCharging)"); lost.fulfill()
            default: break
            }
        }
        waitUntil(2, "dump") { e.snapshot.ovp != nil }
        try e.startCharge(ChargeParams(v: 4.2, i: 0.4, cutoff: 0.08, maxMin: 240), guards: false)
        fake.freeze()
        wait(for: [lost], timeout: 12)
        XCTAssertEqual(events, ["finished false false", "closed", "lost true"])
        XCTAssertFalse(e.isConnected)
        XCTAssertFalse(e.isCharging)
    }

    /// The emulator may tick once more after the client closed its end: that must not kill the app.
    func testEmulatorOutlivesItsClient() {
        let fake = FakeDPS150()
        Darwin.close(fake.clientFD)
        Thread.sleep(forTimeInterval: 1.2)
        fake.close()
    }
}
