// SPDX-License-Identifier: GPL-3.0-or-later
// Installs the firmware from this repository over the same serial port that controls the
// device. The firmware (0.7.0 and later) starts its updater, which comes back as the same
// USB device and speaks the protocol described in firmware/app/core/update.h.
// An interrupted update leaves the updater in the device: running this again finishes it.
import Foundation

public struct FirmwareImage {
    public static let base = 0x0800_7800, room = 0x33800   // APP_ADDR and APP_ROOM of the firmware
    public static let sector = 2048
    public let bytes: [UInt8]
    public let version: String

    /// nil: not a firmware for the DPS-150 that can be installed this way.
    public init?(_ data: Data) {
        let b = [UInt8](data)
        func word(_ off: Int) -> Int { Int(le32(b, off)) }
        guard b.count > Self.sector, b.count <= Self.room,
              (0x2000_0001...0x2000_8000).contains(word(0)), word(0) % 8 == 0,
              word(4) % 2 == 1, (Self.base + 1 ..< Self.base + b.count).contains(word(4)),
              Array(b[28..<32]) == Array("D150".utf8) else { return nil }
        let at = word(32) - Self.base
        guard b.indices.contains(at), let end = b[at...].prefix(16).firstIndex(of: 0), end > at,
              b[at..<end].allSatisfy({ (0x21...0x7E).contains($0) }) else { return nil }
        bytes = b
        version = String(decoding: b[at..<end], as: UTF8.self)
    }
}

public enum FirmwareUpdateError: LocalizedError, Equatable {
    case oldFirmware(String), busy, noAnswer, refused, interrupted

    public var errorDescription: String? {
        switch self {
        case .oldFirmware(let v): L("В приборе прошивка %@: она ещё не умеет обновляться из приложения. Один раз установите новую прошивку через диск прибора.", v)
        case .busy: L("Прибор занят: выключите выход, программу и заряд.")
        case .noAnswer: L("Прибор не отвечает. Проверьте кабель и порт.")
        case .refused: L("Прибор не принял прошивку.")
        case .interrupted: L("Обновление прервано. Прибор ждёт прошивку: подключите его к компьютеру и повторите обновление.")
        }
    }
}

/// The factory firmware ("V1.2") and ours before 0.7.0 have no updater.
public func firmwareHasUpdater(_ version: String) -> Bool {
    version.first?.isNumber == true && version.compare("0.7.0", options: .numeric) != .orderedAscending
}

public let firmwareTagPrefix = "firmware-v"

/// The newest firmware release among the tags of the repository, if it is newer than the installed version.
public func newerFirmware(tags: [String], than installed: String) -> String? {
    tags.filter { $0.hasPrefix(firmwareTagPrefix) }
        .max { $0.compare($1, options: .numeric) == .orderedAscending }
        .flatMap { $0.dropFirst(firmwareTagPrefix.count).compare(installed, options: .numeric) == .orderedDescending ? $0 : nil }
}

private func le32(_ b: [UInt8], _ off: Int) -> UInt32 { (0..<4).reduce(0) { $0 | UInt32(b[off + $1]) << (8 * UInt32($1)) } }
private func bytes32(_ v: UInt32) -> [UInt8] { (0..<4).map { UInt8(truncatingIfNeeded: v >> (8 * UInt32($0))) } }

func crc32(_ b: [UInt8]) -> UInt32 {
    ~b.reduce(~0) { c, x in (0..<8).reduce(c ^ UInt32(x)) { r, _ in r >> 1 ^ (r & 1 == 1 ? 0xEDB8_8320 : 0) } }
}

/// Blocks until the device runs the new firmware; call it off the main thread, with the port closed.
/// `progress` is 0...1 and comes on the calling thread.
public func installFirmware(_ image: FirmwareImage, port: String, progress: (Double) -> Void) throws {
    try startUpdater(port)
    let link = try connectToUpdater(port)
    let size = UInt32(image.bytes.count)
    try link.request(.begin, size, bytes32(crc32(image.bytes)))
    for off in stride(from: 0, to: image.bytes.count, by: FirmwareImage.sector) {
        let end = min(off + FirmwareImage.sector, image.bytes.count)
        try link.request(.data, UInt32(off), Array(image.bytes[off..<end]))
        progress(Double(end) / Double(image.bytes.count))
    }
    try link.request(.end, 0, [], timeout: 5)
    link.close()
    // the device restarts; done when the firmware itself answers
    let limit = monotonic() + 20
    repeat {
        Thread.sleep(forTimeInterval: 0.5)
        if let l = try? Link(port), l.firmwareVersion() == image.version { return }
    } while monotonic() < limit
    throw FirmwareUpdateError.noAnswer
}

private func startUpdater(_ port: String) throws {
    let link: Link
    do { link = try Link(port) } catch { throw FirmwareUpdateError.noAnswer }
    defer { link.close() }
    // no answer: the updater may be there already, after an interrupted update
    guard let version = link.firmwareVersion() else { return }
    // the factory firmware and ours before 0.7.0 are not sent a register they do not know
    guard firmwareHasUpdater(version) else {
        throw FirmwareUpdateError.oldFirmware(version)
    }
    link.write(buildFrame(Cmd.set, Reg.update, Array("UPD1".utf8)))
    switch link.frame(Reg.update, timeout: 5)?.payload.first {
    case 0: return
    case 1: throw FirmwareUpdateError.busy
    case nil: throw FirmwareUpdateError.noAnswer
    default: throw FirmwareUpdateError.refused
    }
}

/// The device leaves the bus and comes back under the same name: the name is made from its serial number.
private func connectToUpdater(_ port: String) throws -> Link {
    let limit = monotonic() + 15
    repeat {
        if let link = try? Link(port), (try? link.request(.hello, 0, [], timeout: 1, tries: 1)) != nil { return link }
        Thread.sleep(forTimeInterval: 0.25)
    } while monotonic() < limit
    throw FirmwareUpdateError.noAnswer
}

private final class Link {
    enum Command: UInt8 { case hello = 1, begin, data, end }
    private let fd: Int32
    private var open = true

    init(_ port: String) throws {
        fd = try openSerial(port)
        _ = ioctl(fd, TIOCEXCL)
        _ = fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK)   // a device that stopped reading must not hang us
    }

    deinit { close() }

    func close() {
        if open { Darwin.close(fd) }
        open = false
    }

    @discardableResult func write(_ b: [UInt8]) -> Bool {
        var sent = 0
        let limit = monotonic() + 3
        while sent < b.count, monotonic() < limit {
            let n = b[sent...].withUnsafeBytes { Darwin.write(fd, $0.baseAddress, $0.count) }
            if n > 0 { sent += n; continue }
            guard n == 0 || errno == EAGAIN || errno == EINTR else { return false }
            var p = pollfd(fd: fd, events: Int16(POLLOUT), revents: 0)
            _ = poll(&p, 1, 50)
        }
        return sent == b.count
    }

    /// What has come within 50 ms; nil: the port is gone.
    private func read() -> [UInt8]? {
        var p = pollfd(fd: fd, events: Int16(POLLIN), revents: 0)
        guard poll(&p, 1, 50) > 0 else { return [] }
        var b = [UInt8](repeating: 0, count: 512)
        let n = Darwin.read(fd, &b, b.count)
        if n > 0 { return Array(b[..<n]) }
        return n < 0 && (errno == EAGAIN || errno == EINTR) ? [] : nil
    }

    func frame(_ reg: UInt8, timeout: Double) -> Frame? {
        let parser = FrameParser(), limit = monotonic() + timeout
        while monotonic() < limit, let b = read() {
            if let f = parser.feed(b).first(where: { $0.reg == reg }) { return f }
        }
        return nil
    }

    func firmwareVersion() -> String? {
        write(frameSession(true))
        Thread.sleep(forTimeInterval: Device.writeGap)
        write(frameGet(Reg.firmwareVersion))
        let f = frame(Reg.firmwareVersion, timeout: 1.5)
        write(frameSession(false))
        Thread.sleep(forTimeInterval: Device.writeGap)
        return f.map { String(decoding: $0.payload, as: UTF8.self) }
    }

    /// A lost request or answer is repeated: the updater takes the same piece twice.
    func request(_ c: Command, _ arg: UInt32, _ data: [UInt8], timeout: Double = 2, tries: Int = 4) throws {
        let head = [0xA5, c.rawValue] + bytes32(arg) + [UInt8(data.count & 0xFF), UInt8(data.count >> 8)] + data
        let packet = head + bytes32(crc32(head))
        for attempt in 0..<tries {
            if attempt > 0 { Thread.sleep(forTimeInterval: 0.4) }   // the updater drops half a request after 0.3 s
            guard write(packet) else { break }
            var got: [UInt8] = []
            let limit = monotonic() + timeout
            reading: while monotonic() < limit, let b = read() {
                got += b
                while let i = got.firstIndex(of: 0x5A), got.count >= i + 11 {
                    let a = Array(got[i..<i + 11])
                    guard crc32(Array(a[..<7])) == le32(a, 7) else { got.removeFirst(i + 1); continue }
                    got.removeFirst(i + 11)
                    if a[1] == 0 { break reading }          // the request came damaged: send it again
                    guard a[1] == c.rawValue else { continue }
                    if a[2] == 0 { return }
                    throw FirmwareUpdateError.refused
                }
            }
        }
        throw c == .hello ? FirmwareUpdateError.noAnswer : .interrupted
    }
}
