#include "lang.h"
#include <string.h>

uint8_t ui_lang;

/* The fonts have no letter yo. V, A, W and Ah stay in Latin letters, as on the front panel */
static const char *const ru[][2] = {
    /* keys */
    { "Done", "ОК" }, { "Cancel", "Отбой" }, { "Next", "Далее" }, { "Menu", "Меню" }, { "Reset", "Сброс" }, { "Graph", "Граф." }, { "Stats", "Стат." },
    { "Prog", "Прогр." }, { "Charge", "Заряд" }, { "Zero", "Сброс" }, { "Set", "Уст." }, { "Load", "Вызов" }, { "Back", "Назад" }, { "Cursor", "Метка" },
    { "Check", "Тест" }, { "Edit", "Ввод" }, { "Switch", "Смена" }, { "Open", "Выбор" }, { "Restore", "Да" }, { "Start", "Старт" },
    { "Discard", "Отбой" }, { "Save", "Запись" }, { "Keys locked", "Блокировка" }, { "hold RUN", "держать RUN" },
    /* update */
    { "Installing the firmware", "Установка прошивки" }, { "Do not unplug the cable", "Не отключайте кабель" },
    /* main screen */
    { "ON", "ВКЛ" }, { "OFF", "ВЫКЛ" }, { "PAUSE", "ПАУЗА" }, { "Vin low", "Мал вход" }, { "V set", "Уст. V" }, { "I set", "Уст. I" }, { "Run ", "Цикл " }, { "Step ", "Шаг " },
    { "Fault", "Сбой" }, { ": output off", ": выход отключен" }, { "Measurement stopped", "Измерение остановилось" },
    { "Fast current protection tripped", "Сработала быстрая защита по току" }, { "Current limit does not hold", "Ток не удерживается" },
    { "Temperature sensor fault", "Неисправен датчик температуры" }, { "Input ", "Вход " }, { " is under the ", " ниже порога " }, { " is over the ", " выше порога " }, { " limit", "" },
    /* charging */
    { "CHARGE", "ЗАРЯД" }, { "DONE", "ГОТОВО" }, { "STOPPED", "СТОП" }, { "Output was turned off", "Выход был отключен" }, { "Voltage above the target", "Напряжение выше заданного" },
    { "Time limit reached", "Вышло время заряда" }, { "No battery, or it is full", "Нет батареи или она полная" }, { "Input voltage is too low", "Мало напряжение на входе" },
    { "Lead", "Свинец" }, { "Disconnect the battery", "Отключите батарею" }, { "Charge to", "Заряд до" }, { "Stop at", "Стоп при" }, { "In", "Дано" }, { "Time limit", "Не дольше" },
    { "Battery", "Батарея" }, { "Capacity", "Емкость" }, { "Speed", "Скорость" }, { "Cells in series", "Банок последовательно" }, { "Current", "Ток" }, { "Charge a battery", "Заряд батареи" },
    { "Start with empty cells: it stops by charge", "Только разряженные: стоп по емкости" }, { "Ventilate the room. No float charge afterwards", "Проветривайте. Без подзаряда" },
    { "One cell only. Check the polarity", "Одна банка. Проверьте полярность" }, { "Li-ion 3.80 V storage", "Li-ion 3.80 V хранение" },
    { "Lead 6 V", "Свинец 6 V" }, { "Lead 12 V", "Свинец 12 V" }, { "Lead 12 V gel", "Свинец 12 V гель" },
    /* program */
    { "Program", "Программа" }, { "Kind", "Вид" }, { "On-off cycles", "Циклы вкл-выкл" }, { "List of steps", "Список шагов" }, { "Repeat", "Повторы" }, { "Until stopped", "Пока не остановят" },
    { "On for", "Включен" }, { "Off for", "Выключен" }, { "Not used", "Нет" }, { " V for", " V на" }, { "Output off", "Выход выключен" },
    { "V and I as set on the main screen", "V и I берутся с главного экрана" }, { "Current as set on the main screen", "Ток берется с главного экрана" },
    /* memory */
    { "Memory", "Память" }, { "Now", "Сейчас" }, { "Load M", "Вызвать M" }, { "The output is on: it goes from ", "Выход включен, напряжение сразу сменится: с " }, { " V to ", " V на " }, { " V at once.", " V." },
    { "Zero: Load leaves it as it is.", "Ноль: порог не меняется." }, { "Nothing changes before Load.", "Вступит в силу по «Вызов»." }, { ": saved", ": записано" },
    /* menu */
    { "Power", "Защита" }, { "System", "Система" }, { "About", "О приборе" }, { "Overvoltage", "Напряжение, OVP" }, { "Overcurrent", "Ток, OCP" }, { "Overpower", "Мощность, OPP" },
    { "Overheat", "Нагрев, OTP" }, { "Input undervoltage", "Мало на входе, LVP" }, { "Model", "Модель" }, { "Firmware", "Прошивка" }, { "Serial", "Номер" },
    { "Input", "Вход" }, { "Temperature", "Температура" }, { "User", "Своя" }, { "Factory", "Заводская" }, { "None", "Нет" },
    { "Key sound", "Звук кнопок" }, { "Melody volume", "Громкость мелодий" }, { "Alarm volume", "Громкость тревоги" }, { "Alarm sound", "Сигнал тревоги" }, { "Screen off after", "Гасить экран через" },
    { "Brightness", "Яркость" }, { "Theme", "Тема" }, { "Language", "Язык" }, { "USB-PD input", "Вход USB-PD" }, { "Calibration", "Калибровка" }, { "Output off after", "Выкл. выход через" },
    { "Output off at", "Выкл. выход при" }, { "Output off below", "Выкл. при токе ниже" }, { "Fuse: off at I limit", "Предохранитель по току" }, { "Soft start", "Плавный пуск" },
    { "Current range", "Диапазон тока" }, { "Current zero", "Ноль тока" }, { "RUN key turns output on", "RUN включает выход" }, { "PC may turn output on", "ПК включает выход" },
    { "PC may turn output off", "ПК выключает выход" }, { "Triple", "Тройной" }, { "Siren", "Сирена" }, { "Chime", "Перезвон" }, { "Beeps", "Гудки" }, { "Long", "Длинный" },
    { "Never", "Никогда" }, { "Off", "Выкл" }, { "On", "Вкл" }, { "Light", "Светлая" }, { "Dark", "Темная" }, { "A only", "Только A" }, { "Auto", "Авто" }, { "Measured", "Измеренный" },
    { "Restore factory", "Вернуть заводскую" }, { "Voltage", "Напряжение" }, { "Current, mA range", "Ток, диапазон mA" }, { "Current, \xC2\xB5" "A range", "Ток, диапазон \xC2\xB5" "A" },
    { " s", " с" }, { " min", " мин" }, { " h", " ч" }, { ".5 h", ".5 ч" }, { "s", "с" }, { "min", "мин" }, { "h", "ч" }, { "days", "сут" }, { "years", "лет" },
    /* statistics */
    { "Statistics", "Статистика" }, { "Load ", "Нагрузка " }, { "Minimum", "Минимум" }, { "Average", "Среднее" }, { "Maximum", "Максимум" }, { "Time", "Время" }, { "Lasts", "Хватит на" },
    /* calibration */
    { "Voltage calibration", "Калибровка напряжения" }, { "Current calibration", "Калибровка тока" },
    { "Connect only a voltmeter to the output. The output goes up to 26 V. At each point enter what the meter shows. Holds for the present input voltage.",
      "Подключите к выходу только вольтметр. На выходе будет до 26 V. В каждой точке введите показание вольтметра. Действует для нынешнего напряжения на входе." },
    { "Connect only an ammeter to the output, 10 A socket. Currents up to 4.8 A. At each point enter what the meter shows. Unplug the PC.",
      "Подключите к выходу только амперметр, гнездо 10 A. Ток будет до 4.8 A. В каждой точке введите показание амперметра. Отключите ПК." },
    { "Connect only an ammeter to the output, mA socket. Currents 5 and 35 mA. At each point enter what the meter shows. Unplug the PC.",
      "Подключите к выходу только амперметр, гнездо mA. Ток 5 и 35 mA. В каждой точке введите показание амперметра. Отключите ПК." },
    { "Connect a 10 k\xCE\xA9 resistor and a microammeter in series. Currents up to 0.5 mA. At each point enter what the meter shows. Unplug the PC.",
      "Подключите последовательно резистор 10 k\xCE\xA9 и микроамперметр. Ток до 0.5 mA. В каждой точке введите показание прибора. Отключите ПК." },
    { "Your own calibration is erased. The factory table was never changed and is used again.", "Своя калибровка будет стерта. Заводская таблица не менялась, прибор снова возьмет ее." },
    { "Done. Largest error was ", "Готово. Наибольшая ошибка была " }, { " Calibrated up to ", " Откалибровано до " },
    { "Rejected: the values differ too much from the present calibration. Check the meter and try again.", "Отклонено: значения слишком далеки от нынешней калибровки. Проверьте мультиметр и повторите." },
    { "Stopped: the output or the input voltage changed. Nothing was saved.", "Остановлено: изменилось напряжение на выходе или входе. Ничего не записано." },
    { "Meter shows", "Мультиметр показывает" }, { "Wait", "Ждите" }, { "This unit shows", "Прибор показывает" }, { "Output is overloaded: check the wiring", "Выход перегружен: проверьте провода" },
    { "No current: is the ammeter connected?", "Нет тока: амперметр подключен?" }, { "Waiting for the output", "Ждем выход" },
    /* notes */
    { "Busy: press RUN to stop", "Занят. Остановка: RUN" }, { "Turn the output off first", "Сначала выключите выход" }, { "No calibration: output disabled", "Нет калибровки, не включить" },
    { "Set a voltage and a time first", "Задайте напряжение и время" }, { "Output did not start", "Выход не включился" }, { "RUN key may not turn output on", "Включение RUN запрещено" },
    { "Battery voltage is too high", "Напряжение батареи велико" }, { "Turn output on without load", "Включите выход без нагрузки" }, { "Zeroing: keep the load off", "Ищу ноль без нагрузки" },
    { "Current zero is set", "Ноль тока установлен" }, { "Zero failed: load connected?", "Не вышло: есть нагрузка?" }, { "Factory calibration is back", "Калибровка снова заводская" },
    { "Factory calibration not found", "Нет заводской калибровки" }, { "Calibration saved", "Калибровка записана" }, { "Calibration was not saved", "Калибровка не записана" },
    { "Cannot start: check input, limits", "Проверьте вход и пороги" }, { "Hold Start to charge", "Для заряда держите «Старт»" }, { "Hold Start to run the program", "Для запуска держите «Старт»" },
    { "PC ground: current may read low", "Земля ПК занижает ток" }, { "PC ground may bypass CC", "Земля ПК может обойти CC" },
    { "PC link lost: output off", "Нет связи с ПК, выход выкл" }, { "Fuse: current limit reached", "Сработал предохранитель" }, { "Program finished", "Программа закончена" },
    { "Program: output did not start", "Выход не включился" }, { "Auto off: ", "Автовыкл.: " }, { "Off: ", "До " }, { "below ", "ток ниже " }, { " passed", " прошло" }, { " reached", " набрано" },
    { " V limits the output", " V ограничивает выход" }, { "OVP raised to ", "OVP поднят до " },
    /* board check */
    { "Board check", "Проверка платы" }, { "hold Home: exit", "Home: выход" }, { "Encoder", "Энкодер" }, { "Set voltage", "Уставка напряжения" }, { "Set current", "Уставка тока" },
    { "user", "своя" }, { "factory", "заводская" }, { "none", "нет" }, { "USB: open", "USB: связь" },
};

const char *T(const char *en)
{
    if (ui_lang != LANG_RU || !en) return en;
    for (unsigned k = 0; k < sizeof ru / sizeof *ru; k++) if (ru[k][0][0] == en[0] && !strcmp(ru[k][0], en)) return ru[k][1];
    return en;
}
