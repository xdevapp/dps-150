/* Calibration against a multimeter: a simulated device whose true coefficients differ from its table.
 * Shared by both models. The including file provides: CAL_PAGE, d, pw_sp, pw_cal, pw_on, now_cal (ms),
 * cal_shot(name). */
static calibration_t real_cal;
#if HAS_RANGES
static range_t cal_rng = RANGE_A;
#endif
static linear_t skew(linear_t l, float k, float dd) { return (linear_t){ l.k * k, l.d + dd }; }
static void cal_real(void)
{
    real_cal = d.cal_now;
    for (int i = 0; i < 3; i++) {
        real_cal.v_set.seg[i] = skew(real_cal.v_set.seg[i], 0.992f + 0.004f * (float)i, 6); real_cal.v_meas.seg[i] = skew(real_cal.v_meas.seg[i], 1.009f - 0.003f * (float)i, 0.008f);
        real_cal.i_set.seg[i] = skew(real_cal.i_set.seg[i], 1.008f, -9); real_cal.i_meas.seg[i] = skew(real_cal.i_meas.seg[i], 0.988f, 0.003f);
    }
#if HAS_RANGES
    real_cal.i_ma = skew(real_cal.i_ma, 1.012f, 60e-6f); real_cal.i_ua = skew(real_cal.i_ua, 0.985f, 2e-6f);
#endif
}
static const linear_t *cal_seg(const segmented_t *s, float x) { return &s->seg[x < s->t1 ? 0 : x < s->t2 ? 1 : 2]; }
static float inv(const linear_t *l, float y) { return (y - l->d) / l->k; }
/* What is really on the output and what the ADC sees; returns the multimeter reading */
static float cal_truth(cal_kind_t kind, float pin[PIN_COUNT])
{
    const float sv = setpoint_volts(pw_sp), si = setpoint_amps(pw_sp);
    float v = inv(cal_seg(&real_cal.v_set, sv), (float)cal_vset_pwm_q8(&pw_cal, sv) / 256.0f), i = 0;
    bool cc = kind == CALJ_AMP || kind == CALJ_MA;
    if (cc) { i = inv(cal_seg(&real_cal.i_set, si), (float)cal_iset_pwm_q8(&pw_cal, si) / 256.0f); v = 0.1f; }
    if (kind == CALJ_UA) i = v / 10000.0f;
    if (!pw_on) v = i = 0;
    memset(pin, 0, sizeof(float) * PIN_COUNT);
    pin[PIN_VIN] = 20.0f / VIN_DIVIDER; pin[PIN_TEMP] = 1.65f; pin[PIN_STATUS] = cc ? 0.5f : 3.3f;
    pin[PIN_VOUT] = inv(cal_seg(&real_cal.v_meas, sv), v);
    pin[PIN_IOUT] = inv(&real_cal.i_meas.seg[0], i); if (pin[PIN_IOUT] >= I_MEAS_PIN_THRESHOLD) pin[PIN_IOUT] = inv(&real_cal.i_meas.seg[1], i);
#if HAS_RANGES
    if (!pw_on) cal_rng = RANGE_A; else cal_rng = range_next(cal_rng, i);
    if (cal_rng < flr) cal_rng = flr;
    pin[PIN_W_UA + cal_rng] = 1; pin[PIN_MA] = inv(&real_cal.i_ma, i); pin[PIN_UA] = inv(&real_cal.i_ua, i);
#endif
    return kind == CALJ_VOLT ? v : i;
}
static float cal_tick(cal_kind_t kind, int n)
{
    float pin[PIN_COUNT], m = 0;
    while (n--) { device_apply(&d); m = cal_truth(kind, pin); now_cal += 100; device_measure(&d, pin, now_cal); }
    return m;
}
/* Largest errors of the output (against the multimeter) and of the reading */
static void cal_errors(cal_kind_t kind, float *out, float *show)
{
    static const setpoints_t at[4][4] = { { { 1000, 100 }, { 4000, 100 }, { 9000, 100 }, { 17000, 100 } }, { { 3000, 300 }, { 3000, 1500 }, { 3000, 2500 }, { 3000, 4500 } },
        { { 3000, 3 }, { 3000, 10 }, { 3000, 20 }, { 3000, 38 } }, { { 200, 10 }, { 1000, 10 }, { 2000, 10 }, { 3800, 10 } } };
    setpoints_t keep = d.sp; *out = *show = 0; pw_on = true;
    for (int i = 0; i < 4; i++) {
        d.sp = at[kind][i]; float m = cal_tick(kind, 12), e = fabsf(m - (kind == CALJ_VOLT ? setpoint_volts(d.sp) : setpoint_amps(d.sp))), s = fabsf((kind == CALJ_VOLT ? d.v_out : d.i_out) - m);
        if (e > *out) *out = e;
        if (s > *show) *show = s;
    }
    pw_on = false; d.sp = keep; cal_tick(kind, 3);
}
/* One pass entering the true readings; skew_ref: error of the multimeter */
static void cal_enter(cal_kind_t kind, float skew_ref, const char *shot)
{
    for (int guard = 0; caljob_active(&d.job) && guard < 40; guard++) {
        float m = cal_tick(kind, 5); if (shot && d.job.step == 1 && d.job.state == CALJ_SETTLE) cal_shot("wait");
        m = cal_tick(kind, 25);
        CHECK(d.job.state == CALJ_ENTRY, "point %d kind %d", d.job.step, kind);
        caljob_turn(&d.job, 4, (int32_t)(m * skew_ref * cal_format[kind].scale + 0.5f) - d.job.entry);
        if (shot && d.job.step == 1) cal_shot("entry");
        device_cal_next(&d);
    }
}
static void t_calibration(void)
{
    const cal_kind_t last = HAS_RANGES ? CALJ_UA : CALJ_AMP;
    /* largest error allowed after calibration: output, reading */
    static const float lim[4][2] = { { 0.004f, 0.003f }, { 0.004f, 0.003f }, { 1, 10e-6f }, { 1, 0.1e-6f } };
    ask("CAL:RES", ""); cal_tick(CALJ_VOLT, 20); cal_real();
    setpoints_t sp = d.sp;
    for (cal_kind_t k = CALJ_VOLT; k <= last; k++) {
        float o0, s0, o1, s1;
        cal_errors(k, &o0, &s0);
        calibration_t was = d.cal_now;
        CHECK(device_cal_start(&d, k), "start %d", k); cal_enter(k, 1, k == CALJ_AMP ? 0 : "x");
        CHECK(d.job.state == CALJ_RESULT && !pw_on, "result %d: %d", k, d.job.state); cal_shot("result");
        CHECK(!memcmp(&was, &d.cal_now, sizeof was), "nothing changes before Save"); CHECK(device_cal_end(&d, true), "save");
        cal_errors(k, &o1, &s1);
        printf("calibration %d: output error %.6f -> %.6f, reading error %.7f -> %.7f\n", k, (double)o0, (double)o1, (double)s0, (double)s1);
        CHECK(o1 < lim[k][0] && s1 < lim[k][1] && s1 < s0 / 3, "accuracy %d", k);
        CHECK(d.sp.v_mv == sp.v_mv && d.sp.i_ma == sp.i_ma, "the setpoint is unchanged");
    }
    ask("CAL:SOUR?", "USER\n");
    calibration_t good = d.cal; volt_cal_t good_v = d.vin_cal[d.cal_level];
    device_load(&d, CAL_PAGE, sector); cal_tick(CALJ_VOLT, 20); CHECK(!memcmp(&good, &d.cal, sizeof good) && !memcmp(&good_v, &d.vin_cal[d.cal_level], sizeof good_v), "calibration survives a restart");
    /* refusals: an entry is limited to 5 % off the expected value, a result that is still too far off is rejected; cancel; output switched off; input level changed */
    calibration_t keep = d.cal_now;
    device_cal_start(&d, CALJ_VOLT); cal_tick(CALJ_VOLT, 25); int32_t e0 = d.job.entry0; caljob_turn(&d.job, 0, 9); CHECK(d.job.entry <= e0 + e0 / 20 + 50, "upper entry limit"); caljob_turn(&d.job, 0, -9); CHECK(d.job.entry >= 0 && d.job.entry >= e0 - e0 / 20 - 50, "lower entry limit");
    device_cal_end(&d, false); CHECK(!pw_on && d.job.state == CALJ_IDLE && !memcmp(&keep, &d.cal_now, sizeof keep), "cancelled");
    device_cal_start(&d, CALJ_AMP); cal_tick(CALJ_AMP, 25); d.job.entry += 200; device_cal_next(&d); cal_enter(CALJ_AMP, 1.09f, 0); { cal_state_t was = d.job.state; d.job.state = CALJ_REJECTED; cal_shot("rejected"); d.job.state = was; } /* the Rejected screen, for the picture */ CHECK(!device_cal_end(&d, d.job.state != CALJ_RESULT) && !memcmp(&keep, &d.cal_now, sizeof keep), "wrong readings are rejected");
    device_cal_start(&d, CALJ_VOLT); cal_tick(CALJ_VOLT, 25); pw_on = false; cal_tick(CALJ_VOLT, 2); CHECK(d.job.state == CALJ_STOPPED, "output switched off"); cal_shot("stopped"); device_cal_end(&d, true); CHECK(!memcmp(&keep, &d.cal_now, sizeof keep), "STOPPED saves nothing");
    device_cal_start(&d, CALJ_AMP); cal_tick(CALJ_VOLT, 60); CHECK(d.job.state == CALJ_SETTLE && d.job.step == 0, "waits while no ammeter is connected"); cal_shot("noamm"); device_cal_end(&d, false);
    CHECK(!device_cal_end(&d, true), "nothing to save");
    { caljob_t j; CHECK(caljob_start(&j, CALJ_VOLT, 9, 30, 5) && j.count == 4 && j.plan[3].v_mv == 7500, "9 V input: %u %u", j.count, j.plan[3].v_mv); CHECK(caljob_start(&j, CALJ_VOLT, 28, 12, 5) && j.plan[3].v_mv <= 11400, "OVP limit"); CHECK(!caljob_start(&j, CALJ_VOLT, 2, 30, 5), "input too low");
      CHECK(caljob_start(&j, CALJ_AMP, 20, 30, 2) && j.count == 4 && j.plan[3].i_ma == 1900, "OCP limit"); CHECK(!caljob_start(&j, CALJ_VOLT, NAN, 30, 5), "NaN"); }
    device_cal_start(&d, CALJ_VOLT); cal_tick(CALJ_VOLT, 25); { char r[64]; out_t o; out_init(&o, r, sizeof r); device_line(&d, "CAL:VSET 0,500,1", 16, &o); CHECK(!memcmp(&keep, &d.cal_now, sizeof keep), "CAL command during a calibration run"); ask("SYST:ERR?", "-221,\"Settings conflict\"\n"); }
    cal_enter(CALJ_VOLT, 1, 0); CHECK(d.job.state == CALJ_RESULT, "result"); { float pin[PIN_COUNT]; for (int i = 0; i < 30; i++) { cal_truth(CALJ_VOLT, pin); pin[PIN_VIN] = 12.0f / VIN_DIVIDER; now_cal += 100; device_measure(&d, pin, now_cal); } }
    CHECK(d.job.state == CALJ_STOPPED && !device_cal_end(&d, true), "input changed before Save");
    /* way back: the factory table is the same after all of this, so the factory firmware still reads its own data */
    { stock_settings_t st; CHECK(stock_parse(CAL_PAGE, STOCK_PAGE_LEN, &st) == STOCK_OK && !memcmp(&st.cal, &d.cal_stock, sizeof st.cal), "the factory table is intact"); }
    CHECK(device_cal_reset(&d) && !d.cal_user && !memcmp(&d.cal, &d.cal_stock, sizeof d.cal), "reset to factory calibration");
}
