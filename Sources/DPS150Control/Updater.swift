// SPDX-License-Identifier: GPL-3.0-or-later
// Updates from GitHub Releases: a check on launch and on demand, a sheet with
// the release notes, download and install. The same for the firmware of the device
// (releases firmware-vX.Y.Z), checked when a device connects.
// Enabled only if Info.plist has a non-empty DPSUpdateRepo ("owner/repository") —
// project.yml sets it for the regular build; in the App Store build it is empty
// (the App Store does the updating there) and `swift run` has no such key.
// The firmware comes from DPSFirmwareRepo, which the App Store build has as well.
// Installing works only when the app is signed with a certificate that has a Team ID:
// the downloaded build must satisfy the designated requirement of the current one (the same
// identifier and the same team). Ad-hoc builds have nothing to check against — for those
// we open the release page.
import AppKit
import DPS150Kit
import DPSBridgeKit
import Security
import SwiftUI

struct Release: Decodable {
    struct Asset: Decodable {
        let name: String
        let browser_download_url: String
    }
    let tag_name: String
    let body: String?
    let html_url: String
    let assets: [Asset]

    var version: String {
        for p in [firmwareTagPrefix, "v"] where tag_name.hasPrefix(p) { return String(tag_name.dropFirst(p.count)) }
        return tag_name
    }

    // ponytail: GitHub Markdown is shown as text with inline markup (bold, links);
    // headings and lists stay as "##" and "-". Full rendering — if it becomes a nuisance.
    var notes: AttributedString {
        let text = body?.isEmpty == false ? body! : L("Описание релиза не заполнено.")
        return (try? AttributedString(markdown: text, options: .init(
            interpretedSyntax: .inlineOnlyPreservingWhitespace))) ?? AttributedString(text)
    }
}

@Observable final class Updater {
    static let shared = Updater()

    private static func repo(_ key: String) -> String? {
        (Bundle.main.object(forInfoDictionaryKey: key) as? String).flatMap { $0.isEmpty ? nil : $0 }
    }
    let repo = Updater.repo("DPSUpdateRepo")
    private let firmwareRepo = Updater.repo("DPSFirmwareRepo")
    let current = Bundle.main.object(forInfoDictionaryKey: "CFBundleShortVersionString") as? String ?? "—"
    var available: Release?
    var installing = false

    var enabled: Bool { repo != nil }

    /// manual: also report "no updates" and network errors.
    func check(manual: Bool) {
        // DPS150_UPDATE_URL — overrides the address to test updating without GitHub (file:// will do).
        guard let repo, let url = URL(string: ProcessInfo.processInfo.environment["DPS150_UPDATE_URL"]
                                      ?? "https://api.github.com/repos/\(repo)/releases/latest") else { return }
        URLSession.shared.dataTask(with: url) { data, _, err in
            let rel = data.flatMap { try? JSONDecoder().decode(Release.self, from: $0) }
            DispatchQueue.main.async { [self] in
                guard let rel else {
                    if manual {
                        alert(L("Не удалось проверить обновления: %@",
                                err?.localizedDescription ?? L("неожиданный ответ сервера")))
                    }
                    return
                }
                if rel.version.compare(current, options: .numeric) == .orderedDescending {
                    available = rel
                } else if manual {
                    alert(L("У вас последняя версия (%@).", current))
                }
            }
        }.resume()
    }

    // ---- firmware of the device -----------------------------------------------

    var firmware: Release?
    var firmwareLoading = false

    /// Called once per connection. Silent when there is nothing newer, no network, or the device is busy.
    func checkFirmware(installed: String) {
        // DPS150_FIRMWARE_URL — as DPS150_UPDATE_URL, for the list of releases.
        guard let firmwareRepo, let url = URL(string: ProcessInfo.processInfo.environment["DPS150_FIRMWARE_URL"]
                                              ?? "https://api.github.com/repos/\(firmwareRepo)/releases?per_page=100") else { return }
        URLSession.shared.dataTask(with: url) { data, _, _ in
            guard let all = data.flatMap({ try? JSONDecoder().decode([Release].self, from: $0) }),
                  let tag = newerFirmware(tags: all.map(\.tag_name), than: installed),
                  let rel = all.first(where: { $0.tag_name == tag }), rel.firmwareFile != nil else { return }
            DispatchQueue.main.async { [self] in
                let m = AppModel.shared
                if m.connected, m.state.fwVersion == installed, m.canUpdateFirmware { firmware = rel }
            }
        }.resume()
    }

    func installFirmware(_ rel: Release) {
        guard let url = rel.firmwareFile else { return }
        firmwareLoading = true
        URLSession.shared.dataTask(with: url) { data, _, err in
            let image = data.flatMap { FirmwareImage($0) }
            DispatchQueue.main.async { [self] in
                firmwareLoading = false
                let m = AppModel.shared
                guard let image, image.version == rel.version else {
                    firmware = nil
                    return alert(L("Не удалось скачать прошивку: %@", err?.localizedDescription ?? L("неожиданный ответ сервера")))
                }
                guard m.connected, m.canUpdateFirmware else {
                    firmware = nil
                    return alert(FirmwareUpdateError.busy.localizedDescription)
                }
                m.install(image) { self.firmware = nil }
            }
        }.resume()
    }

    // ---- installing ----------------------------------------------------------

    private static let selfCode: SecStaticCode? = {
        var code: SecCode?
        var st: SecStaticCode?
        guard SecCodeCopySelf([], &code) == errSecSuccess, let code,
              SecCodeCopyStaticCode(code, [], &st) == errSecSuccess else { return nil }
        return st
    }()

    /// Whether our signature has a Team ID (i.e. the build is not ad-hoc).
    let canInstall: Bool = {
        var info: CFDictionary?
        guard let code = selfCode,
              SecCodeCopySigningInformation(code, SecCSFlags(rawValue: kSecCSSigningInformation), &info) == errSecSuccess
        else { return false }
        return (info as? [String: Any])?[kSecCodeInfoTeamIdentifier as String] != nil
    }()

    /// The downloaded app must be signed the same way as the current one.
    private func verify(_ app: URL) throws {
        var req: SecRequirement?
        var new: SecStaticCode?
        guard let code = Self.selfCode,
              SecCodeCopyDesignatedRequirement(code, [], &req) == errSecSuccess, let req,
              SecStaticCodeCreateWithPath(app as CFURL, [], &new) == errSecSuccess, let new else {
            throw UpdateError(errorDescription: L("Не удалось проверить подпись обновления"))
        }
        let flags = SecCSFlags(rawValue: kSecCSCheckAllArchitectures | kSecCSCheckNestedCode | kSecCSStrictValidate)
        guard SecStaticCodeCheckValidity(new, flags, req) == errSecSuccess else {
            throw UpdateError(errorDescription: L("Подпись обновления не совпадает с подписью этого приложения"))
        }
    }

    func install(_ rel: Release) {
        if AppModel.shared.engine.chargeNeedsApp {
            return alert(L("Идёт заряд. Обновите приложение после его окончания."))
        }
        if AppModel.shared.updating != nil {
            return alert(L("Идёт установка прошивки. Обновите приложение после её окончания."))
        }
        guard canInstall, let asset = rel.assets.first(where: { $0.name.hasSuffix(".zip") }),
              let url = URL(string: asset.browser_download_url) else {
            if let page = URL(string: rel.html_url) { NSWorkspace.shared.open(page) }
            available = nil
            return
        }
        installing = true
        URLSession.shared.downloadTask(with: url) { [self] tmp, _, err in
            var failure: String?
            do {
                guard let tmp else { throw err ?? URLError(.badServerResponse) }
                let fm = FileManager.default
                let dst = Bundle.main.bundleURL
                // a temporary folder on the same volume as the app — so that the replacement is atomic
                let dir = try fm.url(for: .itemReplacementDirectory, in: .userDomainMask,
                                     appropriateFor: dst, create: true)
                defer { try? fm.removeItem(at: dir) }
                let unzip = Process()
                unzip.executableURL = URL(fileURLWithPath: "/usr/bin/ditto")
                unzip.arguments = ["-x", "-k", tmp.path, dir.path]
                try unzip.run()
                unzip.waitUntilExit()
                guard unzip.terminationStatus == 0,
                      let app = try fm.contentsOfDirectory(at: dir, includingPropertiesForKeys: nil)
                          .first(where: { $0.pathExtension == "app" }) else {
                    throw UpdateError(errorDescription: L("В архиве обновления нет приложения"))
                }
                try verify(app)
                _ = try fm.replaceItemAt(dst, withItemAt: app)
            } catch {
                failure = error.localizedDescription
            }
            DispatchQueue.main.async { [self] in
                installing = false
                if let failure {
                    alert(L("Не удалось установить обновление: %@", failure))
                    if let page = URL(string: rel.html_url) { NSWorkspace.shared.open(page) }
                    return
                }
                // Relaunch: the new instance starts once this one exits.
                let p = Process()
                p.executableURL = URL(fileURLWithPath: "/bin/sh")
                p.arguments = ["-c", "sleep 1; /usr/bin/open \"$0\"", Bundle.main.bundlePath]
                try? p.run()
                // Not NSApp.terminate: it does nothing while the update sheet is open.
                AppModel.shared.stopRecording()
                AppModel.shared.disconnect()
                exit(0)
            }
        }.resume()
    }
}

private extension Release {
    /// The image for the DPS-150; the DPS-150P has another one, which must not get into this device.
    var firmwareFile: URL? { assets.first { $0.name == "DPS-150.bin" }.flatMap { URL(string: $0.browser_download_url) } }
}

struct UpdateError: LocalizedError {
    var errorDescription: String?
}

struct UpdateSheet: View {
    @Bindable var u: Updater
    let rel: Release

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            Text(L("Доступна новая версия %@", rel.version)).font(.title2.bold())
            Text(L("У вас установлена версия %@.", u.current)).foregroundStyle(cDim)
            ScrollView {
                Text(rel.notes).textSelection(.enabled)
                    .frame(maxWidth: .infinity, alignment: .leading).padding(10)
            }
            .background(cTile)
            HStack {
                if u.installing { ProgressView().controlSize(.small); Text("Загрузка и установка…") }
                Spacer()
                Button("Позже") { u.available = nil }.keyboardShortcut(.cancelAction)
                if u.canInstall {
                    Button("Страница релиза") { URL(string: rel.html_url).map { _ = NSWorkspace.shared.open($0) } }
                    Button("Обновить и перезапустить") { u.install(rel) }.keyboardShortcut(.defaultAction)
                } else {
                    Button("Открыть страницу релиза") { u.install(rel) }.keyboardShortcut(.defaultAction)
                }
            }
            .disabled(u.installing)
        }
        .padding(16)
        .frame(width: 560, height: 420)
        .background(.black)
        .modifier(AppLook())
    }
}

struct FirmwareSheet: View {
    @Bindable var u: Updater
    @Bindable var m: AppModel
    let rel: Release
    @State private var installed = ""

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            Text(L("Доступна новая прошивка %@", rel.version)).font(.title2.bold())
            Text(L("В приборе установлена версия %@.", installed)).foregroundStyle(cDim)
            ScrollView {
                Text(rel.notes).textSelection(.enabled)
                    .frame(maxWidth: .infinity, alignment: .leading).padding(10)
            }
            .background(cTile)
            if let done = m.updating {
                ProgressView(value: done) { Text("Установка прошивки… Не отключайте кабель") }
            } else {
                Text("Перед установкой отключите нагрузку и батарею от выхода. Не отключайте кабель, пока обновление не закончится.")
                HStack {
                    if u.firmwareLoading { ProgressView().controlSize(.small); Text("Загрузка прошивки…") }
                    Spacer()
                    Button("Позже") { u.firmware = nil }.keyboardShortcut(.cancelAction)
                    Button("Страница релиза") { URL(string: rel.html_url).map { _ = NSWorkspace.shared.open($0) } }
                    Button("Установить прошивку") { u.installFirmware(rel) }.keyboardShortcut(.defaultAction)
                        .disabled(!m.connected || !m.canUpdateFirmware)
                }
                .disabled(u.firmwareLoading)
            }
        }
        .padding(16)
        .frame(width: 560, height: 420)
        .background(.black)
        .modifier(AppLook())
        .onAppear { installed = m.state.fwVersion ?? "—" }
        .interactiveDismissDisabled(u.firmwareLoading || m.updating != nil)
    }
}
