// SPDX-License-Identifier: GPL-3.0-or-later
// DPS-150 emulator on a socketpair — for demo mode and tests (a pty will not do:
// tcsetattr on it is forbidden in the App Store sandbox). A Li-ion cell is
// "connected" to the output, so CC/CV and the end of charge behave roughly
// like in real life (time runs `speedup` times faster). A program runs into a 10 Ω resistor.
import DPSBridgeKit
import Foundation

public final class FakeDPS150 {
    /// Client end for `Device(fd:)`; Device closes it.
    public let clientFD: Int32
    private let master: Int32
    private let q = DispatchQueue(label: "dps150.fake")
    private let timer: DispatchSourceTimer
    private let rx: DispatchSourceRead
    private let parser = FrameParser(header: headerTX)
    private var closed = false

    private let speedup: Double
    private let cap: Double
    private var soc: Double
    private let rInt = 0.12
    private let vin = 20.4
    private let temp = 27.0
    private var vset = 5.0
    private var iset = 1.0
    private var outOn = false
    private var metering = false
    private var ah = 0.0
    private var wh = 0.0
    private var presets: [(Double, Double)] = [(3.3, 1), (5, 1), (9, 1), (12, 1), (4.2, 0.5), (3.6, 0.5)]
    private var prot: [UInt8: Double] = [Reg.ovp: 31, Reg.ocp: 5.2, Reg.opp: 155, Reg.otp: 80, Reg.lvp: 4.5]
    private var brightness: UInt8 = 10
    private var volume: UInt8 = 5
    private var v = 0.0
    private var i = 0.0
    private var mode: UInt8 = 1
    private var last = monotonic()
    private let fw: String
    private var extras = DeviceExtras()
    private var run = ProgramRun()
    private var program: [StepProgram.Step] = []   // the running one: writing another does not change it
    private var due = 0.0
    private var ccSince: Double?
    private var charge = ChargeRun()
    private var plan = (max: 0.0, maxMah: 0.0)   // seconds; 0 — no stop by capacity
    private var since = (start: 0.0, low: 0.0, idle: 0.0)
    private var hasExtras: Bool { fw.hasPrefix("0.6") || hasCharge }
    private var hasCharge: Bool { fw.hasPrefix("0.8") }

    public var outputOn: Bool { q.sync { outOn } }
    public func protection(_ reg: UInt8) -> Double { q.sync { prot[reg]! } }

    public init(speedup: Double = 60, cellCapacityAh: Double = 0.8, startSoc: Double = 0.15,
                fw: String = "0.8.0 (emu)") {
        var fds: [Int32] = [0, 0]
        precondition(socketpair(AF_UNIX, SOCK_STREAM, 0, &fds) == 0, "socketpair")
        master = fds[0]
        clientFD = fds[1]
        // Either end may still write after the other has closed: an error then, not a SIGPIPE that kills the app.
        var on: Int32 = 1
        for fd in fds { setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &on, socklen_t(MemoryLayout<Int32>.size)) }
        _ = fcntl(master, F_SETFL, fcntl(master, F_GETFL) | O_NONBLOCK)
        self.speedup = speedup
        self.fw = fw
        extras.cells = Array(repeating: [0, 0], count: 6)
        extras.program.steps = [.init(v: 3.3, s: 2), .init(v: 0, s: 1), .init(v: 5, s: 2)]
        extras.program.times = 3
        cap = cellCapacityAh
        soc = startSoc
        timer = DispatchSource.makeTimerSource(queue: q)
        rx = DispatchSource.makeReadSource(fileDescriptor: master, queue: q)

        timer.schedule(deadline: .now() + 0.5, repeating: 0.5)
        timer.setEventHandler { [unowned self] in tick() }
        rx.setEventHandler { [unowned self] in
            var buf = [UInt8](repeating: 0, count: 256)
            let n = read(master, &buf, buf.count)
            if n > 0 { parser.feed(Array(buf[..<n])).forEach(handle) }
        }
        timer.resume()
        rx.resume()
    }

    /// The device goes silent (a hung firmware, a dead cable): for link-loss tests.
    public func freeze() {
        timer.cancel()
        rx.cancel()
    }

    public func close() {
        guard !closed else { return }
        closed = true
        timer.cancel()
        rx.cancel()
        q.sync {}
        Darwin.close(master)
    }

    deinit { close() }

    // ---- cell model ----------------------------------------------------------

    private func ocv() -> Double {
        let s = max(0, min(1, soc))
        return 3.0 + 0.55 * pow(s, 0.35) + 0.65 * pow(s, 2.2)
    }

    private func physics(_ dt: Double) {
        guard outOn else { v = 0; i = 0; mode = 1; return }
        if run.running {
            let set = program[run.step].v
            i = min(set / 10, iset)
            mode = set / 10 > iset ? 0 : 1
            v = i * 10
            return
        }
        let ocv = ocv()
        let iCV = max(0, (vset - ocv) / rInt)
        if iCV >= iset { i = iset; mode = 0 } else { i = iCV; mode = 1 }
        v = ocv + i * rInt
        let dah = i * dt * speedup / 3600
        soc += dah / cap
        if metering { ah += dah; wh += dah * v }
        if charge.running { charge.mah += dah * 1000 }
    }

    // ---- functions of our firmware --------------------------------------------

    private func off(_ why: UInt8) {
        if outOn || run.running { run.why = why }
        run.running = false
        if charge.running { charge.state = .off }
        outOn = false
    }

    private func startCharge(_ p: [UInt8]) {
        func u16(_ at: Int) -> Double { Double(Int(p[at]) | Int(p[at + 1]) << 8) }
        let v = u16(0) / 1000, i = u16(2) / 1000
        charge.refusal = outOn || run.running ? 1 : !(1...30).contains(v) || !(0.01...5.1).contains(i) ? 7 : v > vin - 0.3 ? 3 : ocv() > v + 0.15 ? 4 : 0
        guard charge.refusal == 0 else { return }
        charge = ChargeRun()
        charge.state = .running
        (charge.v, charge.i, charge.cutoff) = (v, i, u16(4) / 1000)
        plan = (u16(6) * 60, u16(8) + u16(10) * 65536)
        let now = monotonic()
        since = (now, now, now)
        (vset, iset, outOn, ah, wh) = (v, i, true, 0, 0)
    }

    private func chargeTick(_ now: Double) {
        guard charge.running else { return }
        charge.elapsed = now - since.start
        charge.cv = mode == 1
        if !(charge.cv && i < charge.cutoff) { since.low = now }
        if i >= 0.005 { since.idle = now }
        charge.low = Int(now - since.low)
        let end: ChargeRun.State? = charge.elapsed >= plan.max ? .timeout
            : plan.maxMah > 0 && charge.mah >= plan.maxMah ? .doneByCapacity
            : now - since.idle > 8 && charge.mah < 0.01 ? .noCurrent : now - since.low >= 10 ? .done : nil
        guard let end else { return }
        off(ProgramRun.Why.charge)
        charge.state = end
    }

    private func enter(_ now: Double) {
        due = now + program[run.step].s
        run.live = program[run.step].v > 0
        outOn = run.live
    }

    private func startProgram() {
        run.refusal = 0
        if outOn || run.running { run.refusal = 1; return }
        if extras.program.top(setpoint: vset) <= 0 { run.refusal = 3; return }
        if extras.program.top(setpoint: vset) > vin - 0.1 { run.refusal = 4; return }
        let p = extras.program
        program = p.cycles ? [.init(v: vset, s: p.on), .init(v: 0, s: p.off)] : p.steps
        run = ProgramRun()
        run.running = true
        run.steps = program.count
        run.rounds = extras.program.cycles ? extras.program.cycleTimes : extras.program.times
        enter(monotonic())
    }

    private func programTick(_ now: Double) {
        guard run.running, now >= due else { return }
        run.step += 1
        if run.step == program.count {
            run.step = 0
            run.round += 1
            if run.rounds > 0 && run.round >= run.rounds { return off(ProgramRun.Why.finished) }
        }
        enter(now)
    }

    private func fuseTick(_ now: Double) {
        guard outOn, !charge.running, mode == 0, extras.fuse > 0 else { ccSince = nil; return }
        let since = ccSince ?? now
        ccSince = since
        if now - since >= Double(extras.fuse) / 1000 { off(ProgramRun.Why.fuse) }
    }

    private func runPayload() -> [UInt8] {
        let left = run.running ? Int(max(0, due - monotonic()) * 1000) : 0
        func u16(_ v: Int) -> [UInt8] { [UInt8(v & 0xFF), UInt8(v >> 8 & 0xFF)] }
        return [run.running ? 1 : 0, run.live ? 1 : 0, UInt8(run.step), UInt8(run.steps)]
            + u16(run.round) + u16(run.rounds) + u16(left) + u16(left >> 16) + [outOn ? 0 : run.why, run.refusal]
    }

    private func chargePayload() -> [UInt8] {
        charge.why = outOn ? 0 : run.why
        return charge.payload
    }

    private func extrasDump() -> [UInt8] {
        extrasPayload(fuse: extras.fuse, ramp: extras.ramp)
            + extras.cells.enumerated().flatMap { cellPayload($0.offset + 1, ovp: $0.element[0], ocp: $0.element[1]).dropFirst() }
            + programPayload(extras.program) + runPayload()
    }

    // ---- I/O -----------------------------------------------------------------

    private func send(_ reg: UInt8, _ payload: [UInt8]) {
        let f = buildFrame(Cmd.get, reg, payload, header: headerRX)
        _ = write(master, f, f.count)   // buffer full (nobody is reading) — the frame is dropped, and that is fine
    }

    private func fb(_ vals: Double...) -> [UInt8] { vals.flatMap(f32Bytes) }

    private func tick() {
        let now = monotonic()
        let was = (outOn, run.why), charging = charge.running
        programTick(now)
        physics(now - last)
        last = now
        fuseTick(now)
        chargeTick(now)
        if charging { send(Reg.charge, chargePayload()) }
        if was.0 != outOn { send(Reg.outputEnable, [outOn ? 1 : 0]) }
        if hasExtras, run.running || was != (outOn, run.why) { send(Reg.run, runPayload()) }
        send(Reg.inputVoltage, fb(vin))
        send(Reg.measurement, fb(v, i, v * i))
        send(Reg.temperature, fb(temp))
        send(Reg.mode, [mode])
        if outOn && metering {
            send(Reg.capacity, fb(ah))
            send(Reg.energy, fb(wh))
        }
    }

    private func dump() -> [UInt8] {
        var b = fb(vin, vset, iset, v, i, v * i, temp)
        for (pv, pa) in presets { b += fb(pv, pa) }
        b += [Reg.ovp, Reg.ocp, Reg.opp, Reg.otp, Reg.lvp].flatMap { fb(prot[$0]!) }
        b += [brightness, volume, metering ? 1 : 0]
        b += fb(ah, wh)
        b += [outOn ? 1 : 0, 0, mode, 0]
        b += fb(vin - 0.2, 5.1, 0, 0, 0, 0, 0)
        return b
    }

    private func handle(_ fr: Frame) {
        let t = fr.reg, p = fr.payload
        if fr.cmd == Cmd.get {
            switch t {
            case Reg.all: send(t, dump())
            case Reg.modelName: send(t, Array("DPS-150".utf8))
            case Reg.hardwareVersion: send(t, Array("V1.0".utf8))
            case Reg.firmwareVersion: send(t, Array(fw.utf8))
            case Reg.extras where hasExtras: send(t, extrasDump())
            case Reg.charge where hasCharge: send(t, chargePayload())
            default: break
            }
            return
        }
        guard fr.cmd == Cmd.set, let b = p.first else { return }
        let f = p.count == 4 ? f32(p) : 0
        switch t {
        case Reg.voltageSet: if !run.running && !charge.running { vset = f }
        case Reg.currentSet: if !run.running && !charge.running { iset = f }
        case Reg.outputEnable:
            if b == 1 { if !run.running { outOn = true } } else { off(ProgramRun.Why.pc) }
            send(t, [outOn ? 1 : 0])
        case Reg.meteringEnable:
            metering = b == 1
            if metering { ah = 0; wh = 0 }
        case Reg.brightness: brightness = b
        case Reg.volume: volume = b
        case Reg.extras where hasExtras && p.count == 4:
            extras.fuse = Int(p[0]) | Int(p[1]) << 8
            extras.ramp = Int(p[2]) | Int(p[3]) << 8
        case Reg.cell where hasExtras && p.count == 5 && b < 6:
            extras.cells[Int(b)] = [Double(Int(p[1]) | Int(p[2]) << 8) / 100, Double(Int(p[3]) | Int(p[4]) << 8) / 1000]
        case Reg.charge where hasCharge && p.count == 12:
            startCharge(p)
            send(t, chargePayload())
            charge.refusal = 0
        case Reg.cell where hasExtras && p.count == 1 && b < 6 && !charge.running:
            (vset, iset) = presets[Int(b)]
            if extras.cells[Int(b)][0] > 0 { prot[Reg.ovp] = extras.cells[Int(b)][0] }
            if extras.cells[Int(b)][1] > 0 { prot[Reg.ocp] = extras.cells[Int(b)][1] }
        case Reg.program where hasExtras && p.count == 44: extras.program = parseProgram(p, 0)
        case Reg.run where hasExtras:
            if b == 1 { startProgram() } else { off(ProgramRun.Why.pc) }
            send(t, runPayload())
            run.refusal = 0
        case Reg.groupBase ..< Reg.groupBase + 12:
            let k = Int(t - Reg.groupBase)
            if k % 2 == 0 { presets[k / 2].0 = f } else { presets[k / 2].1 = f }
        default:
            if prot[t] != nil { prot[t] = f }
        }
    }
}
