/* Output auto off, shared by both models. The including file provides: d, AT_APP, AT_ON (is the output on),
 * at_start(), at_stop(), at_run(amps, number of 0.1 s measurements), at_pick(item, option, OK), at_key(key),
 * at_shot(name), at_reload(). */
static int at_option(int item, const char *text)
{
    for (int k = 0; k < setting_count(item); k++) { char t[40]; out_t o; out_init(&o, t, sizeof t); setting_text(item, k, &o); if (!strcmp(t, text)) return k; }
    CHECK(0, "no option %s", text); return 0;
}
static void at_set(int item, const char *text) { at_pick(item, at_option(item, text), true); CHECK(setting_get(&d, item) == at_option(item, text), "%s is selected", text); }
static void t_auto(void)
{
    for (int i = SET_OFF_TIME; i <= SET_OFF_CURRENT; i++) CHECK(setting_get(&d, i) == 0, "default is Never");
    at_start(); at_run(0.05f, 40000); CHECK(AT_ON, "Never: still on after more than an hour"); at_stop();
    /* time */
    at_set(SET_OFF_TIME, "5 min"); device_stats_reset(&d); at_start(); at_run(0.05f, 3); CHECK(AT_APP.note && !strcmp(AT_APP.note_text, "Off: 5 min"), "note at switch-on: %s", AT_APP.note_text);
    at_run(0.05f, 2985); CHECK(AT_ON, "still on before 5 min"); at_run(0.05f, 20); CHECK(!AT_ON, "off at 5 min");
    CHECK(AT_APP.note && !strcmp(AT_APP.note_text, "Auto off: 5 min passed"), "note says why: %s", AT_APP.note_text); at_shot("auto_time");
    at_run(0, 600); CHECK(AT_APP.note && !AT_ON, "the note stays"); at_key(K_LEFT); CHECK(!AT_APP.note, "a key press clears the note");
    at_start(); at_run(0.05f, 2900); CHECK(AT_ON, "time counts from the new switch-on");
    at_pick(SET_OFF_TIME, at_option(SET_OFF_TIME, "1 min"), false); at_run(0.05f, 5); CHECK(AT_ON && setting_get(&d, SET_OFF_TIME) == at_option(SET_OFF_TIME, "5 min"), "browsing and Back change nothing");
    at_run(0.05f, 120); CHECK(!AT_ON, "the countdown is the same after Back"); at_start(); at_run(0.05f, 600);
    at_set(SET_OFF_TIME, "2 min"); at_run(0.05f, 1100); CHECK(AT_ON, "a new limit counts from the change"); at_run(0.05f, 200); CHECK(!AT_ON, "off at 2 min");
    at_start(); at_run(0.05f, 800); { char t[64]; out_t o; out_init(&o, t, sizeof t); device_line(&d, "OUTP OFF;OUTP ON", 16, &o); } at_run(0.05f, 800); CHECK(AT_ON, "OFF;ON in one line is a new switch-on"); at_stop();
    at_reload(); CHECK(setting_get(&d, SET_OFF_TIME) == at_option(SET_OFF_TIME, "2 min") && d.off_limit.ms == 120000, "the limit survives a restart"); at_set(SET_OFF_TIME, "Never");
    /* charge: 0.5 A, 40 mAh = 288 s; resetting the on-screen counters does not affect it */
    at_set(SET_OFF_CHARGE, "40 mAh"); at_start(); at_run(0.5f, 1500); device_stats_reset(&d); at_run(0.5f, 1330); CHECK(AT_ON, "still on before 40 mAh: %g", d.off_ah); at_run(0.5f, 90); CHECK(!AT_ON && !strcmp(AT_APP.note_text, "Auto off: 40 mAh reached"), "off by charge"); at_shot("auto_charge"); at_set(SET_OFF_CHARGE, "Never");
    /* current: only after it has been above the limit, and then below it for 10 s in a row */
    at_set(SET_OFF_CURRENT, "50 mA"); at_start(); at_run(0.01f, 600); CHECK(AT_ON, "stays on while there has been no load"); at_run(0.2f, 5); at_run(0.01f, 300); CHECK(AT_ON, "a short spike does not count as load");
    at_run(0.2f, 50); at_run(0.01f, 80); at_run(0.2f, 3); at_run(0.01f, 80); CHECK(AT_ON, "a dip shorter than 10 s"); at_run(0.01f, 40); CHECK(!AT_ON && !strcmp(AT_APP.note_text, "Auto off: below 50 mA"), "off by current: %s", AT_APP.note_text); at_shot("auto_current");
    /* all three together: the first one to trigger wins; calibration is not switched off */
    at_set(SET_OFF_TIME, "1.5 h"); at_set(SET_OFF_CHARGE, "5000 mAh"); at_set(SET_OFF_CURRENT, "500 mA"); at_start(); at_run(0.05f, 3); CHECK(!strcmp(AT_APP.note_text, "Off: 1.5 h, 5000 mAh, <500 mA"), "%s", AT_APP.note_text); at_shot("auto_all"); at_stop();
    for (ui_lang = 0; ui_lang < LANG_COUNT; ui_lang++) for (int i = 1; i < setting_count(SET_OFF_TIME); i++) for (int q = 1; q < setting_count(SET_OFF_CHARGE); q++) for (int m = 1; m < setting_count(SET_OFF_CURRENT); m++) {     /* every combination fits the line */
        char t[64]; out_t o; out_init(&o, t, sizeof t); out_str(&o, T("Off: ")); setting_text(SET_OFF_TIME, i, &o); out_str(&o, ", "); setting_text(SET_OFF_CHARGE, q, &o); out_str(&o, ", <"); setting_text(SET_OFF_CURRENT, m, &o);
        CHECK(o.n < sizeof AT_APP.off_text && 35 + fn_text_width(&fn_font_text17, t) <= 312, "width of %s", t);
    }
    at_set(SET_OFF_TIME, "1 min"); at_start(); at_run(0.05f, 620); CHECK(!AT_ON, "the first of three triggers"); at_key(K_LEFT);
    CHECK(device_cal_start(&d, CALJ_VOLT), "calibration starts"); at_run(0, 700); CHECK(AT_ON && caljob_active(&d.job), "calibration is not switched off"); device_cal_end(&d, false); at_run(0, 2);
    /* an index outside the table in the stored record reads as Never */
    d.extra.off_time = d.extra.off_charge = d.extra.off_current = 200; CHECK(!setting_get(&d, SET_OFF_TIME) && !setting_get(&d, SET_OFF_CHARGE) && !setting_get(&d, SET_OFF_CURRENT), "index outside the table");
    d.extra.off_time = d.extra.off_charge = d.extra.off_current = 0; d.save_pending = true; d.off_limit.ms = 0; d.off_limit.ah = d.off_limit.amps = 0;
    /* a record with zeros in the three bytes after battery reads as Never */
    { uint8_t b[EXTRA_LEN]; extra_t e = { .battery = 9 }, got; extra_store(&e, b); const uint8_t want[4] = { 9, 0, 0, 0 }; CHECK(!memcmp(b + 12, want, 4) && extra_load(b, &got) && got.battery == 9 && !got.off_time, "zeros after battery read as Never"); }
}

/* PC commands: reason for switch-off, link watchdog, limits, statistics. Also needs: at_trip(fault_t) */
static void t_pc(void)
{
    char q[64]; out_t o;
#define SAY(line) do { char t_[128]; out_init(&o, t_, sizeof t_); device_line(&d, line, strlen(line), &o); } while (0)
    at_reload(); ask("OUTP:REAS?", "NONE\n"); at_start(); ask("OUTP:REAS?", "ON\n"); at_run(0.1f, 5); at_key(K_RUN); CHECK(!AT_ON, "RUN"); ask("OUTPUT:REASON?", "KEY\n");
    ask("OUTP OFF;OUTP:REAS?", "KEY\n"); ask("VOLT 5;OUTP ON;OUTP OFF;OUTP:REAS?", "PC\n"); SAY("OUTP ON"); at_run(0.1f, 3); ask("*RST", ""); ask("OUTP:REAS?", "PC\n");
    static const char *const f[] = { "OVP", "OCP", "OPP", "OTP", "LVP", "HANG", "FAST", "CC" };
    for (int i = 0; i < 8; i++) { at_start(); at_run(0.1f, 3); at_trip((fault_t)(FAULT_OVP + i)); snprintf(q, sizeof q, "%s\n", f[i]); ask("OUTP:REAS?", q); at_run(0, 3); at_key(K_SWAP); at_run(0, 2); CHECK(!AT_APP.fault, "the fault screen is closed"); ask("OUTP:REAS?", q); }
    /* any limit value from the PC */
    ask("OUTP:AUTO:TIME 90;TIME?", ""); ask("SYST:ERR?", "-113,\"Undefined header\"\n"); ask("OUTP:AUTO:TIME?;OUTP:AUTO:CHAR?;OUTP:AUTO:CURR?", "90.0;0.000;0.000000\n");
    at_start(); at_run(0.1f, 3); CHECK(!strcmp(AT_APP.note_text, "Off: 90 s"), "%s", AT_APP.note_text); at_run(0.1f, 880); CHECK(AT_ON, "still on before 90 s"); at_run(0.1f, 40); CHECK(!AT_ON, "off at 90 s"); ask("OUTP:REAS?", "TIME\n"); at_key(K_LEFT);
    ask("OUTP:AUTO:TIME 0;:OUTP:AUTO:CHAR 2.5;:OUTP:AUTO:CHAR?", "2.500\n"); at_start(); at_run(0.1f, 880); CHECK(AT_ON, "2.5 mAh = 90 s"); at_run(0.1f, 40); CHECK(!AT_ON, "off at 2.5 mAh"); ask("OUTP:REAS?", "CHARGE\n"); at_key(K_LEFT);
    ask("OUTP:AUTO:CHAR 0", ""); ask("OUTP:AUTO:CURR 33mA;:OUTP:AUTO:CURR?", "0.033000\n"); at_start(); at_run(0.1f, 50); at_run(0.02f, 110); CHECK(!AT_ON, "off below 33 mA"); ask("OUTP:REAS?", "CURRENT\n"); at_key(K_LEFT);
    CHECK(!d.extra.off_time && !d.extra.off_charge && !d.extra.off_current && !d.save_pending, "limits from the PC are not written to flash");
    ask("OUTP:AUTO:TIME 604801", ""); ask("SYST:ERR?", "-222,\"Data out of range\"\n"); ask("OUTP:AUTO:TIME -1", ""); ask("SYST:ERR?", "-222,\"Data out of range\"\n"); ask("OUTP:AUTO:CURR 6", ""); ask("SYST:ERR?", "-222,\"Data out of range\"\n");
    at_set(SET_OFF_TIME, "1 min"); ask("OUTP:AUTO:TIME?;:OUTP:AUTO:CURR?", "60.0;0.000000\n"); at_set(SET_OFF_TIME, "Never");
    /* link watchdog */
    ask("OUTP:WATC?", "0\n"); at_start(); at_run(0.1f, 6000); CHECK(AT_ON, "without the watchdog no PC is needed");
    ask("OUTP:WATC 5;WATC?", ""); ask("SYST:ERR?", "-113,\"Undefined header\"\n"); for (int i = 0; i < 20; i++) { at_run(0.1f, 45); ask("OUTP:WATC?", "5\n"); } CHECK(AT_ON, "stays on while the PC talks");
    at_run(0.1f, 45); CHECK(AT_ON, "still on at 4.5 s"); at_run(0.1f, 10); CHECK(!AT_ON && AT_APP.note_stays && !strcmp(AT_APP.note_text, "PC link lost: output off"), "off when the PC goes silent"); at_shot("link_lost"); ask("OUTP:REAS?;:OUTP:WATC?", "LINK;0\n"); at_key(K_LEFT);
    at_start(); at_run(0.1f, 100); CHECK(AT_ON, "the watchdog fires once: output switched on by key stays on"); at_stop();
    ask("OUTP:WATC 5", ""); at_run(0, 70); ask("OUTP:WATC?", "0\n"); CHECK(!AT_APP.note_stays, "output off: no note"); ask("OUTP:WATC 0.5", ""); ask("SYST:ERR?", "-222,\"Data out of range\"\n"); ask("OUTP:WATC 3601", ""); ask("SYST:ERR?", "-222,\"Data out of range\"\n");
    /* statistics */
    ask("MEAS:STAT:RES;:MEAS:STAT?", "NaN,NaN,NaN,0.00000,0.00000,0.0\n"); at_start(); at_run(0.1f, 600); at_run(0.2f, 600); at_stop();
    { char t[128]; float v[6] = { 0 }; out_init(&o, t, sizeof t); device_line(&d, "MEAS:STAT?", 10, &o); CHECK(sscanf(t, "%f,%f,%f,%f,%f,%f", v, v + 1, v + 2, v + 3, v + 4, v + 5) == 6, "%s", t);
      CHECK(fabsf(v[0] - 0.1f) < 0.002f && fabsf(v[1] - 0.15f) < 0.002f && fabsf(v[2] - 0.2f) < 0.002f && fabsf(v[3] - 5.0f) < 0.05f && fabsf(v[4] - 25.0f) < 0.3f && fabsf(v[5] - 120) < 1, "statistics %s", t); }
    CHECK(device_cal_start(&d, CALJ_VOLT), "calibration starts"); at_run(0, 5); ask("OUTP:WATC 1", ""); at_run(0, 15); CHECK(!AT_ON && d.job.state == CALJ_STOPPED, "the watchdog works during calibration too"); device_cal_end(&d, false); at_key(K_LEFT);
#undef SAY
}
