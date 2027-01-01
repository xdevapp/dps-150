// SPDX-License-Identifier: GPL-3.0-or-later
// What the charger screens of the Mac and of the iPad and iPhone offer. The names and notes
// are keys of each app's Localizable.strings.
import Foundation

/// Battery chemistry on the charger screen: profiles, currents, thresholds and warnings depend on it.
public struct Chemistry {
    public let name: String
    /// Target-voltage profiles (v == nil — "Custom"). Empty — NiMH: the voltage limit
    /// is derived from the cell count, and the charge ends on accumulated capacity.
    public let profiles: [(name: String, v: Double?)]
    public let rates: [(name: String, c: Double)]
    public let defRate: Int       // index into rates
    public let cutC: Double       // end-of-charge threshold in CV, as a fraction of capacity
    public let maxV: Double       // for the "Custom" profile: above this we ask again
    public let maxMin: Double     // default timeout
    public let note: String
    public var experimental = false   // never tested on a real battery — show a notice

    /// CC current and end-of-charge threshold, A, for a capacity in mAh.
    public func currents(mAh: Double, rate: Double) -> (i: Double, cutoff: Double) {
        (max(0.01, (mAh / 1000 * rate * 100).rounded() / 100), max(0.01, (mAh / 1000 * cutC * 1000).rounded() / 1000))
    }
}

public let nimhCellV = 1.6        // per-cell voltage limit for NiMH (at 0.1C a cell never reaches it)
public let nimhOvercharge = 1.5   // standard NiMH charge: 0.1C × 15 h = 150 % of capacity

private let liRates: [(name: String, c: Double)] =
    [("0.2C (бережно)", 0.2), ("0.5C (стандарт)", 0.5), ("0.7C", 0.7), ("1C (быстро)", 1.0)]

public let chemistries: [Chemistry] = [
    Chemistry(name: "Li-ion",
              profiles: [("Li-ion 4.20 В (полный заряд)", 4.20), ("Li-ion 4.10 В (щадящий)", 4.10),
                         ("Li-ion 3.80 В (хранение)", 3.80), ("Свой", nil)],
              rates: liRates, defRate: 1, cutC: 0.1, maxV: 4.2, maxMin: 240,
              note: "⚠︎ Одна Li-ion банка, не выше 4.2 В. Сборки из нескольких банок — только с платой балансировки. LiFePO4 заряжайте на своей вкладке."),
    Chemistry(name: "LiFePO4",
              profiles: [("LiFePO4 3.60 В", 3.60), ("LiFePO4 3.45 В (щадящий)", 3.45), ("Свой", nil)],
              rates: liRates, defRate: 1, cutC: 0.1, maxV: 3.65, maxMin: 240,
              note: "⚠︎ Одна LiFePO4 (IFR) банка, не выше 3.65 В. Сборки из нескольких банок — только с платой балансировки."),
    Chemistry(name: "NiMH", profiles: [],
              rates: [("0.1C (стандарт)", 0.1)], defRate: 0, cutC: 0.02, maxV: 0, maxMin: 990,
              note: "⚠︎ NiMH не заряжают по CC/CV. Здесь — стандартный медленный заряд током 0.1C: стоп по набранной ёмкости (150 %) и по таймеру. Ставьте на заряд разряженные банки — счёт идёт от нуля. Быстрый заряд с −ΔV не поддерживается.", experimental: true),
    Chemistry(name: "Свинцовые",
              profiles: [("6 В — 7.20 В", 7.20), ("12 В — 14.40 В", 14.40), ("12 В гелевый — 14.10 В", 14.10),
                         ("Свой", nil)],
              rates: [("0.1C (стандарт)", 0.1), ("0.2C", 0.2), ("0.3C (быстро)", 0.3)],
              defRate: 0, cutC: 0.03, maxV: 14.7, maxMin: 1440,
              note: "⚠︎ Свинцовые 6 и 12 В (AGM, гелевые, с жидким электролитом). Заряжайте в проветриваемом месте. Входное напряжение прибора должно быть выше конечного. После отсечки выход выключается, поддерживающего заряда нет.", experimental: true),
]
