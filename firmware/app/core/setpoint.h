/* Setpoints in whole mV / mA and digit-by-digit editing, as in the factory interface. */
#ifndef SETPOINT_H
#define SETPOINT_H
#include <stdbool.h>
#include <stdint.h>

#define V_MAX_MV 30000u
#define I_MAX_MA 5100u
#define N_PRESETS 6

typedef struct { uint32_t v_mv, i_ma; } setpoints_t;
typedef enum { FIELD_VOLTAGE, FIELD_CURRENT } field_t;
typedef struct {
    field_t field;
    uint8_t digit;                  /* 0 = highest of four */
    bool preset_mode;               /* a preset is selected instead of a field */
    uint8_t preset;                 /* 0..5 */
} editor_t;

#define EDITOR_INIT { FIELD_VOLTAGE, 2, false, 0 }

setpoints_t setpoints_from_float(float v, float i);
setpoints_t setpoints_clamped(setpoints_t s);
static inline float setpoint_volts(setpoints_t s) { return (float)s.v_mv / 1000.0f; }
static inline float setpoint_amps(setpoints_t s) { return (float)s.i_ma / 1000.0f; }

void editor_switch_field(editor_t *e);              /* U -> I -> U */
void editor_rotate(editor_t *e);                    /* V -> A -> preset -> V */
bool editor_selected(const editor_t *e, field_t f);
bool editor_step_preset(editor_t *e, int32_t detents);
void editor_left(editor_t *e);
void editor_right(editor_t *e);
bool editor_step(const editor_t *e, setpoints_t *s, int32_t detents);   /* true if something changed */
void field_text(setpoints_t s, field_t f, char out[5], uint8_t pos[4]); /* "03.56" / "1.000" */
#endif
