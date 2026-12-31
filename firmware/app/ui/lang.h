/* Language of the screens. The English text is the key; a text without a translation is shown as it is. */
#ifndef LANG_H
#define LANG_H
#include <stdint.h>
enum { LANG_EN, LANG_RU, LANG_COUNT };
extern uint8_t ui_lang;
const char *T(const char *en);
#endif
