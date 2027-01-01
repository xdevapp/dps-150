// SPDX-License-Identifier: GPL-3.0-or-later
// The look of the apps, taken from the screens of our firmware (firmware/images): flat square
// tiles on black, a condensed face, and one big panel whose colour says what the output does.
import CoreText
import SwiftUI

public extension Color {
    init(hex: UInt32) {
        self.init(red: Double(hex >> 16 & 0xFF) / 255, green: Double(hex >> 8 & 0xFF) / 255,
                  blue: Double(hex & 0xFF) / 255)
    }
}

public let cGo = Color(hex: 0x217139)      // the output is on; a button that starts something
public let cStop = Color(hex: 0xad3431)    // a protection has tripped; a button that stops
public let cPause = Color(hex: 0xf7a24a)   // pause of a program, warnings; text on it is black
public let cSelect = Color(hex: 0x215184)  // a charge, the selected item
public let cAccent = Color(hex: 0x6ba6e7)  // the selection blue, light enough for text
public let cV = Color(hex: 0xefdb63)       // voltage on a plot
public let cI = Color(hex: 0x8ce3e7)       // current
public let cP = Color(hex: 0xd6d7d6)       // power
public let cText = Color(hex: 0xd6d7d6)
public let cDim = Color(hex: 0xadaead)
public let cFaint = Color(hex: 0x8c8e8c)   // the output is off: figures without a voltage behind them
public let cTile = Color(hex: 0x292829)
public let cOK = Color(hex: 0x5cc47c)      // the green, light enough for text
public let cBad = Color(hex: 0xff7b75)     // the red, light enough for text

/// Gap between tiles.
public let tileGap: CGFloat = 4

public extension Font {
    /// The face of the device's screens: condensed, regular weight, size does the emphasis.
    static func ui(_ size: CGFloat) -> Font {
        hasFace ? .custom(face, fixedSize: size) : .system(size: size).width(.condensed)
    }
    /// The same, following the text size of the system settings.
    static func ui(_ style: TextStyle) -> Font {
        hasFace ? .custom(face, size: points[style] ?? 17, relativeTo: style) : .system(style).width(.condensed)
    }
}

/// The face the firmware's raster fonts are made from; its licence lies next to it.
private let face = "UbuntuCondensed-Regular"
/// It has no ▶ and ⚠: in the strings they carry U+FE0E, or iOS would draw them as colour emoji.
/// Both project.yml files put the file into the app itself: as a resource of the package it came in a bundle of its own,
/// which the export for the Mac App Store left with the wrong signature (ITMS-90284). `swift run` gets the system font.
private let hasFace: Bool = {
    guard let url = Bundle.main.url(forResource: face, withExtension: "ttf") else { return false }
    return CTFontManagerRegisterFontsForURL(url as CFURL, .process, nil)
}()
/// Sizes of the text styles at the default setting of iOS; the face looks smaller than the system's.
private let points: [Font.TextStyle: CGFloat] = [
    .title: 30, .title2: 24, .title3: 22, .headline: 19, .body: 19, .callout: 18, .subheadline: 17, .caption: 14, .caption2: 13,
]

/// The counters of charge and energy as the device writes them: four digits, thousandths of the unit below 10.
public func counterDigits(_ x: Double) -> (value: String, milli: Bool) {
    let u = x * 1e6
    switch u {
    case ..<9_999.5: return (String(format: "%.3f", u / 1e3), true)
    case ..<99_995: return (String(format: "%.2f", u / 1e3), true)
    case ..<999_950: return (String(format: "%.1f", u / 1e3), true)
    case ..<9_999_500: return (String(format: "%.3f", x), false)
    case ..<99_995_000: return (String(format: "%.2f", x), false)
    default: return (String(format: "%.1f", x), false)
    }
}

/// What the main panel says with its colour, as on the device.
public enum PanelState {
    case off, on, pause, charge, fault

    public var fill: Color {
        switch self {
        case .off: cTile
        case .on: cGo
        case .pause: cPause
        case .charge: cSelect
        case .fault: cStop
        }
    }
    public var ink: Color {
        switch self {
        case .off: cFaint
        case .pause: .black
        default: .white
        }
    }
}

/// The main panel: the state on the left, volts and amperes on the right.
public struct MainPanel: View {
    let state: PanelState
    let title: String
    let mode: String
    let notes: [String]
    let volts: String
    let amps: String
    let digits: CGFloat

    /// notes: small lines under the mode (limits, time); digits: size of the figures.
    public init(_ state: PanelState, title: String, mode: String, notes: [String], volts: String, amps: String, digits: CGFloat) {
        (self.state, self.title, self.mode, self.notes) = (state, title, mode, notes)
        (self.volts, self.amps, self.digits) = (volts, amps, digits)
    }

    private func figure(_ s: String, _ unit: String) -> some View {
        HStack(alignment: .lastTextBaseline, spacing: digits * 0.1) {
            Text(s).font(.ui(digits)).monospacedDigit().lineLimit(1).minimumScaleFactor(0.4)
            Text(unit).font(.ui(digits * 0.38)).frame(width: digits * 0.3, alignment: .leading)
        }
        .accessibilityElement(children: .combine)
    }

    public var body: some View {
        // the text beside the figures: words, so lighter than the figures when the output is off
        let ink = state == .off ? cDim : state.ink
        HStack(alignment: .top, spacing: digits * 0.1) {
            VStack(alignment: .leading, spacing: 2) {
                Text(title).font(.ui(digits * 0.38))
                Text(mode).font(.ui(digits * 0.38))
                Spacer(minLength: 0)
                ForEach(notes, id: \.self) { Text($0).font(.ui(max(12, digits * 0.24))).monospacedDigit() }
            }
            .lineLimit(1).minimumScaleFactor(0.6)
            .foregroundStyle(ink)
            Spacer(minLength: 0)
            VStack(alignment: .trailing, spacing: 0) {
                figure(volts, "V")
                figure(amps, "A")
            }
            .foregroundStyle(state.ink)
            .layoutPriority(1)
        }
        .padding(.horizontal, digits * 0.2).padding(.vertical, digits * 0.1)
        .frame(maxWidth: .infinity)
        .background(state.fill)
    }
}

/// A small tile: a dim label on the left, a value on the right.
public struct Tile: View {
    let label: String, value: String, size: CGFloat

    public init(_ label: String, _ value: String, size: CGFloat = 16) {
        (self.label, self.value, self.size) = (label, value, size)
    }

    public var body: some View {
        HStack(spacing: 4) {
            Text(label).foregroundStyle(cDim)
            Spacer(minLength: 0)
            Text(value).monospacedDigit().foregroundStyle(cText).layoutPriority(1)
        }
        .font(.ui(size)).lineLimit(1).minimumScaleFactor(0.6)
        .padding(.horizontal, size * 0.5).padding(.vertical, size * 0.3)
        .frame(maxWidth: .infinity)
        .background(cTile)
        .accessibilityElement(children: .combine)
    }
}

private struct KeyFill: EnvironmentKey { static let defaultValue = cTile }
extension EnvironmentValues {
    /// The ground of a plain key: a tile on black, black on a tile.
    var keyFill: Color {
        get { self[KeyFill.self] }
        set { self[KeyFill.self] = newValue }
    }
}

/// A key: a flat square tile, like the key labels at the bottom of the device's screen.
public struct KeyStyle: ButtonStyle {
    /// A colour of its own for a key that starts, stops or confirms; nil — a plain key.
    var fill: Color?
    @Environment(\.isEnabled) private var enabled
    @Environment(\.keyFill) private var plain

    public init(fill: Color? = nil) { self.fill = fill }

    public func makeBody(configuration c: Configuration) -> some View {
        c.label
            .foregroundStyle(!enabled ? cFaint : fill == nil ? cText : .white)
            .padding(.horizontal, 10).padding(.vertical, 5)
            .background(enabled ? fill ?? plain : plain)
            .brightness(c.isPressed ? 0.15 : 0)
            .contentShape(Rectangle())
    }
}

/// A choice in a row, the selected one on blue, as in the lists of the device.
public struct Segments<T: Hashable>: View {
    @Binding var selection: T
    let items: [(title: String, tag: T)]
    let size: CGFloat, height: CGFloat
    @Environment(\.keyFill) private var plain

    public init(_ selection: Binding<T>, _ items: [(title: String, tag: T)], size: CGFloat = 15, height: CGFloat = 26) {
        _selection = selection
        (self.items, self.size, self.height) = (items, size, height)
    }

    public var body: some View {
        HStack(spacing: tileGap) {
            ForEach(items, id: \.tag) { i in
                let on = i.tag == selection
                Button { selection = i.tag } label: {
                    Text(i.title).font(.ui(size)).lineLimit(1).minimumScaleFactor(0.6)
                        .padding(.horizontal, 6).frame(maxWidth: .infinity, minHeight: height)
                        .foregroundStyle(on ? .white : cDim).background(on ? cSelect : plain)
                        .contentShape(Rectangle())
                }
                .buttonStyle(.plain)
                .accessibilityAddTraits(on ? .isSelected : [])
            }
        }
    }
}

/// A group: the title in a bar, the content on a tile under it.
public struct TileGroupStyle: GroupBoxStyle {
    public init() {}
    public func makeBody(configuration c: Configuration) -> some View {
        VStack(spacing: tileGap) {
            c.label.font(.ui(15)).lineLimit(1).minimumScaleFactor(0.7).fixedSize(horizontal: false, vertical: true).foregroundStyle(cDim)
                .padding(.horizontal, 8).padding(.vertical, 4)
                .frame(maxWidth: .infinity, alignment: .leading).background(cTile)
            c.content.padding(4).frame(maxWidth: .infinity).background(cTile).environment(\.keyFill, .black)
        }
    }
}
