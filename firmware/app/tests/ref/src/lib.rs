#![allow(clippy::missing_safety_doc)]
use dps_core::{calib::*, limits::*, meas::*, protect::*, stock::*};
use std::slice::{from_raw_parts as sl, from_raw_parts_mut as slm};

fn lim(p: *const f32) -> Limits { let l = unsafe { sl(p, 5) }; Limits { ovp_v: l[0], ocp_a: l[1], opp_w: l[2], otp_c: l[3], lvp_v: l[4] } }
fn put(l: &Limits, p: *mut f32) { unsafe { slm(p, 5) }.copy_from_slice(&[l.ovp_v, l.ocp_a, l.opp_w, l.otp_c, l.lvp_v]) }
fn cal(p: *const u8) -> Calibration { StockSettings::parse(unsafe { sl(p, 400) }).unwrap().calibration }

/// Field order in out: boot, limits, v_set, i_set, v_meas, v_set, i_meas, i_set (6 values + t1, t2 each), singles v_m i_m v_s i_s, presets
#[unsafe(no_mangle)] pub unsafe extern "C" fn ref_parse(p: *const u8, n: usize, out: *mut f32) -> i32 {
    match StockSettings::parse(unsafe { sl(p, n) }) {
        Err(ParseError::TooShort) => -2,
        Err(ParseError::Implausible { index }) => index as i32,
        Ok(s) => {
            let c = &s.calibration;
            let mut v = vec![s.boot_flag as f32, s.limits.ovp_v, s.limits.ocp_a, s.limits.opp_w, s.limits.otp_c, s.limits.lvp_v, s.v_set, s.i_set];
            for g in [&c.v_meas, &c.v_set, &c.i_meas, &c.i_set] { for l in &g.seg { v.extend([l.k, l.d]); } v.extend([g.t1, g.t2]); }
            for l in [c.v_meas_single, c.i_meas_single, c.v_set_single, c.i_set_single] { v.extend([l.k, l.d]); }
            for q in s.presets { v.extend([q.v, q.i]); }
            unsafe { slm(out, v.len()) }.copy_from_slice(&v);
            -1
        }
    }
}
#[unsafe(no_mangle)] pub unsafe extern "C" fn ref_calc(page: *const u8, x: *const f32, y: *const f32, n: usize, f: *mut f32, u: *mut u32) {
    let c = cal(page);
    let (x, y, f, u) = unsafe { (sl(x, n), sl(y, n), slm(f, 3 * n), slm(u, 5 * n)) };
    for i in 0..n {
        f[3 * i] = c.output_voltage(x[i], y[i]); f[3 * i + 1] = c.output_current(x[i]); f[3 * i + 2] = input_voltage(x[i]);
        u[5 * i] = c.vset_pwm(x[i]) as u32; u[5 * i + 1] = c.iset_pwm(x[i]) as u32;
        u[5 * i + 2] = c.vset_pwm_q8(x[i]); u[5 * i + 3] = c.iset_pwm_q8(x[i]); u[5 * i + 4] = vin_level(x[i]).map_or(-1i32, |l| l as i32) as u32;
    }
}
#[unsafe(no_mangle)] pub unsafe extern "C" fn ref_protect(page: *const u8, pin: *const f32, vs: f32, has: bool, l: *const f32, out: *mut f32) -> i32 {
    let c = cal(page);
    let pin: [f32; 5] = unsafe { sl(pin, 5) }.try_into().unwrap();
    let m = convert(&pin, has.then_some(&c), vs);
    let t = ntc_celsius(m.temp_pin);
    unsafe { slm(out, 4) }.copy_from_slice(&[m.v_in, m.v_out.unwrap_or(0.0), m.i_out.unwrap_or(0.0), t.unwrap_or(-999.0)]);
    match check(&m, t, &lim(l)) { None => 0, Some(Fault::Ovp) => 1, Some(Fault::Ocp) => 2, Some(Fault::Opp) => 3, Some(Fault::Otp) => 4, Some(Fault::Lvp) => 5 }
}
#[unsafe(no_mangle)] pub unsafe extern "C" fn ref_limit(it: usize, l: *mut f32, digit: usize, steps: i32, txt: *mut u8, pos: *mut u8) -> i32 {
    let (i, mut x) = (LIMIT_ITEMS[it], lim(l));
    i.step(&mut x, digit, steps); put(&x, l);
    let (t, n, p) = i.text(&x);
    unsafe { slm(txt, n) }.copy_from_slice(&t[..n]);
    for (d, q) in unsafe { slm(pos, i.digits()) }.iter_mut().zip(p) { *d = q as u8; }
    n as i32
}
#[unsafe(no_mangle)] pub unsafe extern "C" fn ref_smooth(x: *const f32, n: usize, a: f32, j: f32, out: *mut f32) {
    let mut s = Smooth::default();
    for (o, x) in unsafe { slm(out, n) }.iter_mut().zip(unsafe { sl(x, n) }) { *o = s.update(*x, a, j); }
}

// ------------------------------------------------------------------ setpoints, keys, settings, melodies, SCPI
use dps_core::{config::*, input::Debouncer, melody, scpi, setpoint::*};
use dps_core::scpi::{CalItem, Command as C, Error as E, Perm, PresetPart};

#[repr(C)] pub struct RefCmd { id: u32, index: u32, u: u32, u2: u32, a: f32, b: f32, len: u32, notes: [[u16; 2]; 64] }
fn perm(p: Perm) -> u32 { match p { Perm::KeyOn => 0, Perm::UsbOn => 1, Perm::UsbOff => 2 } }
fn ci(c: CalItem) -> u32 { match c { CalItem::VSet => 0, CalItem::VMeas => 1, CalItem::ISet => 2, CalItem::IMeas => 3 } }
fn li(l: LimitItem) -> u32 { LIMIT_ITEMS.iter().position(|x| *x == l).unwrap() as u32 }
#[unsafe(no_mangle)] pub unsafe extern "C" fn ref_scpi(p: *const u8, n: usize, o: *mut RefCmd) -> i32 {
    let s = std::str::from_utf8(unsafe { sl(p, n) }).unwrap();
    let mut r = RefCmd { id: 255, index: 0, u: 0, u2: 0, a: 0.0, b: 0.0, len: 0, notes: [[0; 2]; 64] };
    let c = match scpi::parse(s) { Ok(c) => c, Err(e) => return e.code() };
    let (id, index, u, u2, a, b) = match c {
        C::Idn => (0, 0, 0, 0, 0., 0.), C::Reset => (1, 0, 0, 0, 0., 0.),
        C::SetVoltage(v) => (2, 0, 0, 0, v, 0.), C::GetVoltage => (3, 0, 0, 0, 0., 0.),
        C::SetCurrent(v) => (4, 0, 0, 0, v, 0.), C::GetCurrent => (5, 0, 0, 0, 0., 0.),
        C::SetOutput(x) => (6, 0, x as u32, 0, 0., 0.), C::GetOutput => (7, 0, 0, 0, 0., 0.), C::GetMode => (8, 0, 0, 0, 0., 0.),
        C::MeasVoltage => (9, 0, 0, 0, 0., 0.), C::MeasCurrent => (10, 0, 0, 0, 0., 0.), C::MeasPower => (11, 0, 0, 0, 0., 0.),
        C::MeasInputVoltage => (12, 0, 0, 0, 0., 0.), C::MeasTemperature => (13, 0, 0, 0, 0., 0.), C::MeasAll => (14, 0, 0, 0, 0., 0.),
        C::SetStream(x) => (15, 0, x as u32, 0, 0., 0.), C::GetStream => (16, 0, 0, 0, 0., 0.),
        C::SetPd(v) => (17, 0, v, 0, 0., 0.), C::GetPd => (18, 0, 0, 0, 0., 0.), C::GetError => (19, 0, 0, 0, 0., 0.),
        C::SetOnSequence(x) => (20, 0, x as u32, 0, 0., 0.), C::SetDither(x) => (21, 0, x as u32, 0, 0., 0.), C::SetRamp(v) => (22, 0, 0, 0, v, 0.),
        C::EnterBootloader => (23, 0, 0, 0, 0., 0.), C::ReadFlash(x) => (24, 0, x, 0, 0., 0.),
        C::SetCal(i, s, k, d) => (25, ci(i), s as u32, 0, k, d), C::GetCal(i, s) => (26, ci(i), s as u32, 0, 0., 0.),
        C::CalSave => (27, 0, 0, 0, 0., 0.), C::CalReset => (28, 0, 0, 0, 0., 0.), C::GetCalSource => (29, 0, 0, 0, 0., 0.),
        C::GetCalVin => (30, 0, 0, 0, 0., 0.), C::GetCalVinStored => (31, 0, 0, 0, 0., 0.), C::ClearCalVin => (32, 0, 0, 0, 0., 0.),
        C::SetPerm(p, x) => (33, perm(p), x as u32, 0, 0., 0.), C::GetPerm(p) => (34, perm(p), 0, 0, 0., 0.), C::Save => (35, 0, 0, 0, 0., 0.),
        C::Beep(h, m) => (36, 0, h as u32, m as u32, 0., 0.), C::SetBeepVolume(v) => (37, 0, v as u32, 0, 0., 0.), C::GetBeepVolume => (38, 0, 0, 0, 0., 0.),
        C::Play(m) => { r.len = m.len as u32; for (d, n) in r.notes.iter_mut().zip(m.as_slice()) { *d = [n.hz, n.ms]; } (39, 0, 0, 0, 0., 0.) }
        C::SetPreset(i, v, a) => (40, i as u32, v.is_some() as u32 | (a.is_some() as u32) << 1, 0, v.unwrap_or(0.), a.unwrap_or(0.)),
        C::GetPreset(i, p) => (41, i as u32, match p { PresetPart::Voltage => 1, PresetPart::Current => 2, PresetPart::Both => 3 }, 0, 0., 0.),
        C::LoadPreset(i) => (42, i as u32, 0, 0, 0., 0.), C::SetLimit(l, v) => (43, li(l), 0, 0, v, 0.), C::GetLimit(l) => (44, li(l), 0, 0, 0., 0.),
    };
    (r.id, r.index, r.u, r.u2, r.a, r.b) = (id, index, u, u2, a, b);
    unsafe { *o = r }; 0
}
#[unsafe(no_mangle)] pub unsafe extern "C" fn ref_message(code: i32, p: *const u8, n: usize) -> bool {
    let s = unsafe { sl(p, n) };
    [E::UndefinedHeader, E::MissingParameter, E::ParameterNotAllowed, E::DataType, E::OutOfRange, E::SettingsConflict, E::Execution, E::Protected, E::SuffixOutOfRange]
        .iter().any(|e| e.code() == code && e.message().as_bytes() == s)
}
/// The commands of one line, separated by '\n'.
#[unsafe(no_mangle)] pub unsafe extern "C" fn ref_split(p: *const u8, n: usize, o: *mut u8) -> usize {
    let s = std::str::from_utf8(unsafe { sl(p, n) }).unwrap();
    let v: String = scpi::split(s).map(|x| format!("{x}\n")).collect();
    unsafe { slm(o, v.len()) }.copy_from_slice(v.as_bytes()); v.len()
}
#[unsafe(no_mangle)] pub unsafe extern "C" fn ref_melody(p: *const u8, n: usize, o: *mut [u16; 2]) -> i32 {
    match melody::parse(std::str::from_utf8(unsafe { sl(p, n) }).unwrap()) {
        Ok(m) => { for (i, x) in m.as_slice().iter().enumerate() { unsafe { *o.add(i) = [x.hz, x.ms] } } m.len as i32 }
        Err(melody::MelodyError::Syntax) => -1, Err(melody::MelodyError::TooLong) => -2 }
}
#[unsafe(no_mangle)] pub unsafe extern "C" fn ref_config(p: *const u8, n: usize, o: *mut u8) -> i32 {
    match Config::from_bytes(unsafe { sl(p, n) }) {
        Ok(c) => { unsafe { slm(o, RECORD_LEN) }.copy_from_slice(&c.to_bytes()); 0 }
        Err(LoadError::NoRecord) => 1, Err(LoadError::BadVersion(_)) => 2, Err(LoadError::BadCrc) => 3 }
}
#[unsafe(no_mangle)] pub unsafe extern "C" fn ref_flags(f: u32, x: u32, o: *mut u32) {
    let (p, s) = (OutputPolicy::from_flags(f), Sound::from_flags(f));
    let b = x.to_le_bytes();
    let p2 = OutputPolicy { key_on: x & 1 != 0, usb_on: x & 2 != 0, usb_off: x & 4 != 0 };
    unsafe { slm(o, 7) }.copy_from_slice(&[p.key_on as u32 | (p.usb_on as u32) << 1 | (p.usb_off as u32) << 2, p2.to_flags(f), ui_from_flags(f) as u32,
        ui_to_flags(f, b[0]), u32::from_le_bytes([s.volume, s.click, s.alarm, s.alarm_tone]),
        Sound { volume: b[0], click: b[1], alarm: b[2], alarm_tone: b[3] }.to_flags(f), volume_index(b[0]) as u32]);
}
#[unsafe(no_mangle)] pub unsafe extern "C" fn ref_journal(p: *const u8, n: usize, o: *mut u32) {
    let (l, f) = journal_scan(unsafe { sl(p, n) });
    unsafe { slm(o, 4) }.copy_from_slice(&[l.is_some() as u32, l.map_or(0, |s| s.v_mv), l.map_or(0, |s| s.i_ma), f.unwrap_or(0) as u32]);
}
#[unsafe(no_mangle)] pub unsafe extern "C" fn ref_jentry(v: u32, i: u32, o: *mut u8) { unsafe { slm(o, 8) }.copy_from_slice(&journal_entry(Setpoints { v_mv: v, i_ma: i })) }
/// Editor state: [field, digit, preset mode, preset, mV, mA]; op 0..6; returns true if something changed.
#[unsafe(no_mangle)] pub unsafe extern "C" fn ref_editor(st: *mut u32, op: u32, n: i32, txt: *mut u8, pos: *mut u8) -> bool {
    let s = unsafe { slm(st, 6) };
    let mut e = Editor { field: if s[0] == 0 { Field::Voltage } else { Field::Current }, digit: s[1] as usize, preset_mode: s[2] != 0, preset: s[3] as u8 };
    let mut sp = Setpoints { v_mv: s[4], i_ma: s[5] };
    let r = match op { 0 => { e.switch_field(); false } 1 => { e.rotate(); false } 2 => { e.left(); false } 3 => { e.right(); false }
        4 => e.step(&mut sp, n), 5 => e.step_preset(n), _ => e.selected(Field::Current) };
    s.copy_from_slice(&[(e.field == Field::Current) as u32, e.digit as u32, e.preset_mode as u32, e.preset as u32, sp.v_mv, sp.i_ma]);
    for (k, f) in [Field::Voltage, Field::Current].into_iter().enumerate() {
        let (t, p) = field_text(&sp, f);
        unsafe { slm(txt.add(5 * k), 5) }.copy_from_slice(&t);
        for (d, x) in unsafe { slm(pos.add(4 * k), 4) }.iter_mut().zip(p) { *d = x as u8; }
    }
    r
}
#[unsafe(no_mangle)] pub unsafe extern "C" fn ref_from_float(v: f32, i: f32, o: *mut u32) { let s = Setpoints::from_float(v, i); unsafe { slm(o, 2) }.copy_from_slice(&[s.v_mv, s.i_ma]) }
#[unsafe(no_mangle)] pub unsafe extern "C" fn ref_debounce(raw: *const u32, t: *const u32, n: usize, o: *mut [u32; 3]) {
    let mut d = Debouncer::new();
    for k in 0..n { unsafe { let e = d.update(*raw.add(k), *t.add(k)); *o.add(k) = [e.held, e.pressed, e.released]; } }
}
