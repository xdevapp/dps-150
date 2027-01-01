// SPDX-License-Identifier: GPL-3.0-or-later
// What runs by itself: a charge (the bridge watches it, or the device itself from firmware 0.8.0) and a program of steps or cycles (the
// device runs it, firmware 0.6.0 and later). The screens only fill in the numbers and start;
// every check is made again on the bridge.
import DPSBridgeKit
import SwiftUI

/// What is running now and the button that stops it.
struct RunningPanel: View {
    let app: AppState

    var body: some View {
        let p = app.client.program
        VStack(spacing: 10) {
            Text(p.msg).font(.ui(.title3)).frame(maxWidth: .infinity, alignment: .leading)
            Button { app.run { await $0.stopProgram() } } label: {
                Text(p.kind == "steps" ? "■ Остановить программу" : "■ Остановить заряд")
                    .font(.ui(28)).frame(maxWidth: .infinity, minHeight: 64)
            }
            .buttonStyle(KeyStyle(fill: cStop))
        }
        .padding(14).background(cTile)
    }
}

/// A number in a form: a tap opens the keypad.
struct NumberRow: View {
    let title: LocalizedStringKey
    let name: String          // the same, for the keypad
    @Binding var value: Double
    let range: ClosedRange<Double>
    let dec: Int
    let unit: String
    let compact: Bool         // the value alone, for several in one row
    @State private var keypad = false

    init(_ key: String, _ value: Binding<Double>, _ range: ClosedRange<Double>, _ dec: Int, _ unit: String, compact: Bool = false) {
        self.compact = compact
        title = LocalizedStringKey(key)
        name = L(key)
        _value = value
        self.range = range
        self.dec = dec
        self.unit = unit
    }

    var body: some View {
        Button { keypad = true } label: {
            let number = Text(fmt(value, dec) + " " + unit).monospacedDigit().foregroundStyle(compact ? .white : cAccent)
            if compact {
                number.frame(maxWidth: .infinity, minHeight: 44).background(.black)
            } else {
                LabeledContent(title) { number }.foregroundStyle(Color.primary)
            }
        }
        .accessibilityLabel(name).accessibilityValue(fmt(value, dec) + " " + unit)
        .sheet(isPresented: $keypad) {
            Keypad(title: name, unit: unit, hi: range.upperBound) { x in
                let k = pow(10, Double(dec))
                value = max((x * k).rounded() / k, range.lowerBound)
            }
        }
    }
}

private struct StartButton: View {
    let title: LocalizedStringKey
    let action: () -> Void

    var body: some View {
        Button(action: action) {
            Text(title).font(.ui(28)).frame(maxWidth: .infinity, minHeight: 56)
        }
        .buttonStyle(KeyStyle(fill: cGo))
        .listRowInsets(EdgeInsets()).listRowBackground(Color.clear)
    }
}

// ---- charge --------------------------------------------------------------

struct ChargeView: View {
    let app: AppState
    @AppStorage("chem") private var chemIndex = 0
    @AppStorage("chCap") private var cap = 800.0
    @State private var profile = 0
    @State private var cells = 1
    @State private var rate = 0.5
    @State private var v = 4.2
    @State private var i = 0.4
    @State private var cutoff = 0.08
    @State private var minutes = 240.0
    @State private var ask = false
    @State private var guards: [GuardInfo]?
    @State private var ready = false

    private var c: BridgeClient { app.client }
    private var chem: Chemistry { chemistries.indices.contains(chemIndex) ? chemistries[chemIndex] : chemistries[0] }
    private var isNiMH: Bool { chem.profiles.isEmpty }
    private var normV: Double {
        isNiMH ? Double(cells) * nimhCellV
            : (chem.profiles.indices.contains(profile) ? chem.profiles[profile].v : nil) ?? chem.maxV
    }

    /// Everything goes to the defaults of the chemistry, as in the Mac app.
    private func reset() {
        profile = 0
        cells = 1
        rate = chem.rates[chem.defRate].c
        minutes = chem.maxMin
        v = normV
        derive()
    }

    private func derive() { (i, cutoff) = chem.currents(mAh: cap, rate: rate) }

    private func start(guards write: Bool?) {
        let p = Program(v: v, i: i, cutoff: cutoff, maxMin: minutes, maxMah: isNiMH ? cap * nimhOvercharge : nil, guards: write)
        Task {
            let a = await c.startCharge(p)
            if a.err == "need_guards", let g = a.guards { guards = g } else if !a.ok { app.show(AppState.text(a)) }
        }
    }

    private var question: String {
        let what = L("До %@ В током %@ А. Проверьте, что аккумулятор подключён к выходу с верной полярностью.", fmt(v, 2), fmt(i, 3))
        return v > normV + 0.05 ? L("⚠︎ %@ В выше нормы для выбранного профиля (%@ В).", fmt(v, 2), fmt(normV, 2)) + "\n" + what : what
    }

    var body: some View {
        List {
            if c.program.state == "running" {
                RunningPanel(app: app).listRowInsets(EdgeInsets()).listRowBackground(Color.clear)
            } else {
                setup.listRowBackground(cTile)
            }
        }
        .modifier(TileForm())
        .onAppear {
            guard !ready else { return }   // coming back to the tab keeps what was typed
            ready = true
            reset()
        }
        .alert("Начать заряд?", isPresented: $ask) {
            Button("Начать") { start(guards: nil) }
            Button("Отмена", role: .cancel) {}
        } message: { Text(question) }
        .alert("Защиты на время заряда", isPresented: Binding(get: { guards != nil }, set: { if !$0 { guards = nil } }),
               presenting: guards) { _ in
            Button("Записать") { start(guards: true) }
            Button("Не записывать") { start(guards: false) }
            Button("Отмена", role: .cancel) {}
        } message: { g in
            Text(L("Записать в прибор %@? Это страховка на случай, если мост зависнет. После заряда прежние значения вернутся сами.",
                   g.map { $0.name.uppercased() + " = " + fmt($0.value, 2) }.joined(separator: ", ")))
        }
    }

    @ViewBuilder private var setup: some View {
        Section {
            Picker("Аккумулятор", selection: $chemIndex) {
                ForEach(chemistries.indices, id: \.self) { Text(LocalizedStringKey(chemistries[$0].name)).tag($0) }
            }
            .onChange(of: chemIndex) { reset() }
            if isNiMH {
                Stepper(L("Число банок: %d", cells), value: $cells, in: 1...12).onChange(of: cells) { v = normV }
            } else {
                Picker("Профиль", selection: $profile) {
                    // elements, not indices: a stale row must not read beyond the new list
                    ForEach(Array(chem.profiles.enumerated()), id: \.offset) { Text(LocalizedStringKey($0.element.name)).tag($0.offset) }
                }
                .id(chemIndex)
                .onChange(of: profile) { if chem.profiles.indices.contains(profile), let x = chem.profiles[profile].v { v = x } }
            }
            NumberRow("Ёмкость", $cap, 50...50_000, 0, L("мА·ч")).onChange(of: cap) { derive() }
            if chem.rates.count > 1 {
                Picker("Скорость", selection: $rate) {
                    ForEach(chem.rates, id: \.c) { Text(LocalizedStringKey($0.name)).tag($0.c) }
                }
                .onChange(of: rate) { derive() }
            }
        } footer: {
            if chem.experimental {
                Text("⚠︎ Экспериментально: эта химия проверена только на эмуляторе, не на реальном аккумуляторе. Не отходите от аккумулятора во время заряда.")
                    .foregroundStyle(cPause)
            }
        }
        Section {
            NumberRow(isNiMH ? "Предел напряжения" : "Конечное напряжение", $v, 1...30, 2, L("В"))
            NumberRow("Ток заряда", $i, 0.01...5.1, 3, L("А"))
            NumberRow("Стоп, когда ток ниже", $cutoff, 0.005...2, 3, L("А"))
            NumberRow("Таймаут", $minutes, 5...1440, 0, L("мин"))
        } footer: {
            Text(LocalizedStringKey(chem.note))
        }
        Section {
            StartButton(title: "▶︎ Начать заряд") { ask = true }
                .disabled(c.link != .online || !c.state.connected)
        } footer: {
            Text("Заряд ведёт мост: он сам остановит его, даже если закрыть это приложение.")
        }
    }
}

// ---- program -------------------------------------------------------------

struct ProgramView: View {
    let app: AppState
    @State private var p = StepProgram()
    @State private var loaded: StepProgram?   // what the device holds, as last shown
    @State private var ask = false

    private var c: BridgeClient { app.client }
    private var vset: Double { c.state.vset ?? 0 }

    /// Follows the device, but does not overwrite what is being edited.
    private func sync() {
        guard let now = c.state.extras?.program, now != loaded else { return }
        loaded = now
        p = now
    }

    private func times(_ v: Binding<Int>) -> Binding<Double> {
        Binding(get: { Double(v.wrappedValue) }, set: { v.wrappedValue = Int($0) })
    }

    /// By index, but safe after a removal: SwiftUI may still read a row that is going away.
    private func step(_ k: Int, _ kp: WritableKeyPath<StepProgram.Step, Double>) -> Binding<Double> {
        Binding(get: { p.steps.indices.contains(k) ? p.steps[k][keyPath: kp] : 0 },
                set: { if p.steps.indices.contains(k) { p.steps[k][keyPath: kp] = $0 } })
    }

    var body: some View {
        List {
            if c.program.state == "running" {
                RunningPanel(app: app).listRowInsets(EdgeInsets()).listRowBackground(Color.clear)
            } else if c.state.extras == nil {
                ContentUnavailableView("Программа недоступна", systemImage: "list.number",
                                       description: Text("Нужен DPS-150 с прошивкой из этого проекта версии 0.6.0 или новее и мост, который её поддерживает."))
            } else {
                editor.listRowBackground(cTile)
            }
        }
        .modifier(TileForm())
        .onChange(of: c.state.extras?.program, initial: true) { sync() }
        .alert("Запустить программу?", isPresented: $ask) {
            Button("Запустить") { app.run { await $0.steps(p, start: true, confirm: true) } }
            Button("Отмена", role: .cancel) {}
        } message: { Text(L("Напряжение на выходе будет до %@ В.", fmt(p.top(setpoint: vset), 2))) }
    }

    @ViewBuilder private var editor: some View {
        Section {
            Segments($p.cycles, [(L("Шаги"), false), (L("Циклы вкл/выкл"), true)], size: 20, height: 44)
                .listRowInsets(EdgeInsets()).listRowBackground(Color.clear)
        }
        if p.cycles {
            Section {
                NumberRow("Включён", $p.on, StepProgram.seconds, 1, L("с"))
                NumberRow("Выключен", $p.off, StepProgram.seconds, 1, L("с"))
                NumberRow("Циклов", times($p.cycleTimes), 0...Double(StepProgram.maxTimes), 0, "")
            } footer: {
                Text(L("0 — до остановки. Напряжение — уставка с пульта: %@ В.", fmt(vset, 2)))
            }
        } else {
            Section {
                ForEach(Array(p.steps.enumerated()), id: \.offset) { k, _ in
                    HStack(spacing: 10) {
                        Text("\(k + 1)").foregroundStyle(cDim).monospacedDigit().frame(width: 16)
                            .accessibilityLabel(L("Шаг %d", k + 1))
                        NumberRow("Напряжение", step(k, \.v), 0...30, 2, L("В"), compact: true)
                        NumberRow("Время", step(k, \.s), StepProgram.seconds, 1, L("с"), compact: true)
                        Button { p.steps.remove(at: k) } label: { Image(systemName: "minus.circle.fill").font(.ui(.title2)) }
                            .foregroundStyle(cBad).accessibilityLabel(L("Удалить шаг %d", k + 1))
                    }
                    .buttonStyle(.borderless)   // otherwise a tap anywhere in the row presses them all
                }
                Button { p.steps.append(.init(v: p.steps.last?.v ?? 5, s: 1)) } label: { Label("Добавить шаг", systemImage: "plus") }
                    .disabled(p.steps.count >= StepProgram.maxSteps)
                NumberRow("Повторов", times($p.times), 0...Double(StepProgram.maxTimes), 0, "")
            } footer: {
                Text("Шаг с напряжением 0 — пауза с выключенным выходом. Повторов 0 — до остановки.")
            }
        }
        Section {
            StartButton(title: "▶︎ Запустить программу") { ask = true }
                .disabled(p.top(setpoint: vset) <= 0 || c.link != .online || !c.state.connected)
        }
        Section {
            Button("Записать в прибор без запуска") {
                Task {
                    let a = await c.steps(p, start: false)
                    app.show(a.ok ? L("Программа записана в прибор") : AppState.text(a))
                }
            }
        } footer: {
            Text("Программу выполняет сам прибор: она продолжится без приложения и без моста. Остановить её можно здесь, кнопкой СТОП или кнопкой RUN на приборе. Ток ограничен уставкой тока с пульта.")
        }
        .disabled(c.link != .online || !c.state.connected)
    }
}
