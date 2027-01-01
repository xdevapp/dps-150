/* Virtual COM port on TinyUSB. The stack runs from the main loop (usb_poll); the interrupt only collects events. */
#include "at32.h"
#include "board.h"
#include "fmt.h"
#include "tusb.h"
#include <string.h>

void OTGFS1_Handler(void);
void OTGFS1_Handler(void) { tud_int_handler(0); }
uint32_t tusb_time_millis_api(void) { return millis(); }

void usb_init(void)
{
    CRM->ahben |= BIT(12);
    (void)CRM->ahben;
    CRM->ahbrst |= BIT(12);
    CRM->ahbrst &= ~BIT(12);
    const tusb_rhport_init_t init = { .role = TUSB_ROLE_DEVICE, .speed = TUSB_SPEED_FULL };
    tusb_init(0, &init);
    /* GCCFG as in opendps150: transceiver on (16), BVALID (19), no VBUS sensing (21): PA9 is not VBUS here */
    REG(0x50000038u) = (REG(0x50000038u) & ~BIT(18)) | BIT(16) | BIT(19) | BIT(21);
}

bool usb_configured(void) { return tud_mounted(); }
bool usb_open(void) { return tud_cdc_connected(); }
void usb_poll(void) { tud_task(); }
int usb_read(void) { return tud_cdc_available() ? (int)tud_cdc_read_char() : -1; }
void usb_detach(void) { tud_disconnect(); }

int usb_line(char *buf, int cap, bool (*binary)(uint8_t c))
{
    static char line[320];
    static int n;
    static bool skip;
    for (int c; tud_cdc_available() && (c = tud_cdc_read_char()) >= 0; ) {
        if (binary((uint8_t)c)) { n = 0; skip = false; continue; }  /* a frame of the factory protocol: whatever stood before it was not a line */
        if (c != '\n' && c != '\r') {
            if (n < (int)sizeof line) line[n++] = (char)c; else skip = true;    /* a line that is too long is discarded */
            continue;
        }
        int len = skip || n > cap ? 0 : n;
        n = 0; skip = false;
        if (len) { memcpy(buf, line, (size_t)len); return len; }
    }
    return -1;
}

bool usb_write(const char *s, uint32_t n)                           /* false: the PC did not take all of it */
{
    if (!tud_cdc_connected()) tud_cdc_write_clear();                /* nobody listens: do not pile up old data */
    for (uint32_t t = millis(); n && millis() - t < 100; tud_task()) {
        uint32_t k = tud_cdc_write(s, n);
        s += k; n -= k;
        tud_cdc_write_flush();
    }
    return !n;
}

/* Measurement stream: a line that does not fit into the buffer is dropped whole; the main loop does not wait */
void usb_write_try(const char *s, uint32_t n)
{
    if (!tud_cdc_connected() || tud_cdc_write_available() < n) return;
    tud_cdc_write(s, n);
    tud_cdc_write_flush();
}

#ifdef UPDATER
#define USB_NAME " updater"
#else
#define USB_NAME " C firmware"
#endif
/* ---- descriptors. VID/PID 2E3C:5740 are the same as in the factory firmware; the manufacturer string "dps150c" tells this firmware apart */
static const tusb_desc_device_t dev_desc = {
    .bLength = sizeof dev_desc, .bDescriptorType = TUSB_DESC_DEVICE, .bcdUSB = 0x0200,
    .bDeviceClass = TUSB_CLASS_MISC, .bDeviceSubClass = MISC_SUBCLASS_COMMON, .bDeviceProtocol = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0 = 64, .idVendor = 0x2E3C, .idProduct = 0x5740, .bcdDevice = 0x0010,
    .iManufacturer = 1, .iProduct = 2, .iSerialNumber = 3, .bNumConfigurations = 1,
};
static const uint8_t cfg_desc[] = {
    TUD_CONFIG_DESCRIPTOR(1, 2, 0, TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN, 0, 100),
    TUD_CDC_DESCRIPTOR(0, 2, 0x81, 8, 0x02, 0x82, 64),
};
const uint8_t *tud_descriptor_device_cb(void) { return (const uint8_t *)&dev_desc; }
const uint8_t *tud_descriptor_configuration_cb(uint8_t i) { (void)i; return cfg_desc; }
const uint16_t *tud_descriptor_string_cb(uint8_t index, uint16_t lang)
{
    static uint16_t d[32];
    char s[32];
    out_t o;
    (void)lang;
    out_init(&o, s, sizeof s);
    switch (index) {
    case 0: d[0] = TUSB_DESC_STRING << 8 | 4; d[1] = 0x0409; return d;
    case 1: out_str(&o, "dps150c"); break;
    case 2: out_str(&o, MODEL_NAME USB_NAME); break;
    case 3: for (int i = 0; i < 3; i++) out_hex(&o, UID[i], 8); break;
    default: return NULL;
    }
    for (size_t i = 0; i < o.n; i++) d[i + 1] = (uint8_t)s[i];
    d[0] = (uint16_t)(TUSB_DESC_STRING << 8 | (2 * o.n + 2));
    return d;
}
