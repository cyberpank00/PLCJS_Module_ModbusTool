#include "ModuleMaps.h"

#include <QStringList>

namespace maps {

// ---- Decoders --------------------------------------------------------------
namespace {

QString decodeBool01(quint16 v)
{
    return v ? QStringLiteral("Да") : QStringLiteral("Нет");
}

// HR116 on every module: 0 = static, 1 = DHCP, 2 = link-local (factory).
QString decodeNetMode(quint16 v)
{
    switch (v) {
    case 0: return QStringLiteral("static");
    case 1: return QStringLiteral("DHCP");
    case 2: return QStringLiteral("link-local");
    default: return QStringLiteral("?");
    }
}

QString decodeLedMode(quint16 v)
{
    switch (v) {
    case 0: return QStringLiteral("ALW_OFF");
    case 1: return QStringLiteral("ALW_ON");
    case 2: return QStringLiteral("STATE_MACHINE");
    default: return QStringLiteral("?");
    }
}

// IR130 on every module: result of the last settings save since boot.
QString decodeSaveResult(quint16 v)
{
    switch (v) {
    case 0: return QStringLiteral("сохранений не было");
    case 1: return QStringLiteral("успешно (Flash + read-back)");
    case 2: return QStringLiteral("ОШИБКА записи");
    default: return QStringLiteral("?");
    }
}

QString decodeModuleId(quint16 v)
{
    switch (v) {
    case 0x12D1: return QStringLiteral("12DI");
    case 0x12D0: return QStringLiteral("12DO");
    case 0x04D1: return QStringLiteral("4RTD");
    case 0x08AC: return QStringLiteral("8AIC");
    case 0x08A0: return QStringLiteral("8AOC");
    case 0x08A7: return QStringLiteral("8UAI");
    case 0x08A5: return QStringLiteral("8AIV");
    case 0x08A8: return QStringLiteral("8AOV");
    case 0x04DD: return QStringLiteral("4RD");
    default: return QStringLiteral("0x%1").arg(v, 4, 16, QChar('0')).toUpper();
    }
}

// On-chip temperature: signed 0.1 °C, transmitted as two's-complement uint16.
QString decodeDeciCelsius(quint16 v)
{
    const qint16 t = static_cast<qint16>(v);
    return QStringLiteral("%1 °C").arg(t / 10.0, 0, 'f', 1);
}

QString decodeFilterMs(quint16 v)
{
    return QStringLiteral("%1 мс").arg(v);
}

QString decodeDiState(quint16 v)
{
    return v ? QStringLiteral("ВКЛ") : QStringLiteral("выкл");
}

// 12-bit DI mask (register 124): show DI12..DI1 as a bit string.
QString decodeDiMask(quint16 v)
{
    QString bits;
    for (int i = 11; i >= 0; --i)
        bits.append(((v >> i) & 1u) ? QLatin1Char('1') : QLatin1Char('0'));
    return QStringLiteral("DI12..DI1: %1").arg(bits);
}

// 12-bit DQ output mask (register 124 on 12DO).
QString decodeDqMask(quint16 v)
{
    QString bits;
    for (int i = 11; i >= 0; --i)
        bits.append(((v >> i) & 1u) ? QLatin1Char('1') : QLatin1Char('0'));
    return QStringLiteral("DQ12..DQ1: %1").arg(bits);
}

// DQ output value echo (0/1).
QString decodeDqState(quint16 v)
{
    return v ? QStringLiteral("ВКЛ") : QStringLiteral("выкл");
}

// DQ comms-loss behaviour: 0=HOLD, 1=ZERO, 2=SAFE.
QString decodeDqLossMode(quint16 v)
{
    switch (v) {
    case 0: return QStringLiteral("HOLD (удержать)");
    case 1: return QStringLiteral("ZERO (в 0)");
    case 2: return QStringLiteral("SAFE (безопасн.)");
    default: return QStringLiteral("?");
    }
}

// DQ comms-loss timeout in units of 100 ms.
QString decodeDqTimeout(quint16 v)
{
    return v == 0 ? QStringLiteral("немедленно")
                  : QStringLiteral("%1 мс").arg(int(v) * 100);
}

// ---- 4RTD decoders ----
// RTD sensor type code (rtd_type_t, order per Application/rtd/rtd_scales.h).
QString decodeRtdType(quint16 v)
{
    static const char *kNames[] = {
        "50М", "Cu50", "50П", "Pt50", "Ni100", "100М", "Cu100", "100П",
        "Pt100", "Ni500", "500М", "Cu500", "500П", "Pt500", "Ni1000",
        "1000М", "Cu1000", "1000П", "Pt1000", "Res 0..200Ω", "Res 0..2kΩ",
    };
    if (v < (sizeof(kNames) / sizeof(kNames[0])))
        return QString::fromUtf8(kNames[v]);
    return QStringLiteral("?");
}

// Full list for the write-field tooltip. First line = short placeholder; the
// rest is shown only in the tooltip (OnlineTab splits at the first '\n').
// Mirrors rtd_scales.h: code — name — material / standard — R0 — gain class.
QString rtdTypeHint()
{
    return QStringLiteral(
        "0..20 — код типа датчика (подробно: наведите курсор)\n"
        "Код  Тип        Материал / стандарт        R0      Класс усиления\n"
        " 0   50М        медь, ГОСТ 6651 (W100=1.428)   50 Ω    0 (PGA 16)\n"
        " 1   Cu50       медь, W100=1.426               50 Ω    0\n"
        " 2   50П        платина, ГОСТ (W100=1.391)     50 Ω    0\n"
        " 3   Pt50       платина, IEC 60751 (1.385)     50 Ω    0\n"
        " 4   Ni100      никель, DIN 43760              100 Ω   1 (PGA 8)\n"
        " 5   100М       медь, ГОСТ 6651                100 Ω   1\n"
        " 6   Cu100      медь, W100=1.426               100 Ω   1\n"
        " 7   100П       платина, ГОСТ                  100 Ω   1\n"
        " 8   Pt100      платина, IEC 60751             100 Ω   1\n"
        " 9   Ni500      никель, DIN 43760              500 Ω   2 (PGA 2)\n"
        "10   500М       медь, ГОСТ 6651                500 Ω   2\n"
        "11   Cu500      медь, W100=1.426               500 Ω   2\n"
        "12   500П       платина, ГОСТ                  500 Ω   2\n"
        "13   Pt500      платина, IEC 60751             500 Ω   2\n"
        "14   Ni1000     никель, DIN 43760              1000 Ω  3 (PGA 1)\n"
        "15   1000М      медь, ГОСТ 6651                1000 Ω  3\n"
        "16   Cu1000     медь, W100=1.426               1000 Ω  3\n"
        "17   1000П      платина, ГОСТ                  1000 Ω  3\n"
        "18   Pt1000     платина, IEC 60751             1000 Ω  3\n"
        "19   R 0..200Ω  сопротивление, 0..32767 = 0..200 Ω   —   1 (PGA 8)\n"
        "20   R 0..2kΩ   сопротивление, 0..32767 = 0..2000 Ω  —   4 (PGA 1)\n"
        "\n"
        "Смена типа меняет класс усиления → канал ~0.75 с не valid; калибровка\n"
        "хранится отдельно для каждого класса. Запись применяется сразу,\n"
        "сохраняется кнопкой SAVE (HR117).");
}

// Compact-block reading (HR 0..3): int16, °C×100 for RTD types or 0..32767
// of the resistance-mode full scale; 0 = disabled, -32768 = fault.
QString decodeRtdReading(quint16 v)
{
    const qint16 s = qint16(v);
    if (s == -32768) return QStringLiteral("FAULT");
    if (s == 0)      return QStringLiteral("0 (выкл / 0.00)");
    return QStringLiteral("%1 °C  |  %2 %% FS")
        .arg(double(s) / 100.0, 0, 'f', 2)
        .arg(double(s) / 32767.0 * 100.0, 0, 'f', 2);
}

QString decodeAlphaMode(quint16 v)
{
    return v ? QStringLiteral("custom W100") : QStringLiteral("по умолчанию");
}

// Gain class (ADS1220 PGA): FS = 4000 Ω / gain.
static const char *kGclassNames[] = {
    "0: 50Ω  (PGA16, FS 250Ω)", "1: 100Ω (PGA8, FS 500Ω)", "2: 500Ω (PGA2, FS 2kΩ)",
    "3: 1000Ω (PGA1, FS 4kΩ)",  "4: R2k  (PGA1, FS 4kΩ)",
};

QString decodeCalRange(quint16 v)
{
    if (v == 0) return QStringLiteral("auto");
    if (v >= 1 && v <= 5) return QStringLiteral("force ") + QString::fromUtf8(kGclassNames[v - 1]);
    return QStringLiteral("?");
}

QString decodeSmoothing(quint16 v)
{
    switch (v) {
    case 0: return QStringLiteral("выкл");
    case 1: return QStringLiteral("слабое (1/4)");
    case 2: return QStringLiteral("среднее (1/8)");
    case 3: return QStringLiteral("сильное (1/16)");
    default: return QStringLiteral("?");
    }
}

QString decodeRtdGclass(quint16 v)
{
    return v < 5 ? QString::fromUtf8(kGclassNames[v]) : QStringLiteral("?");
}

// RTD reading status flags (input registers 324..327).
QString decodeRtdFlags(quint16 v)
{
    QStringList parts;
    if (v & 0x0001u) parts << QStringLiteral("enabled");
    if (v & 0x0002u) parts << QStringLiteral("valid");
    if (v & 0x0004u) parts << QStringLiteral("FAULT");
    switch ((v >> 8) & 0xFFu) {
    case 0: break;
    case 1: parts << QStringLiteral("обрыв / выше шкалы"); break;
    case 2: parts << QStringLiteral("КЗ датчика"); break;
    case 3: parts << QStringLiteral("АЦП не отвечает"); break;
    default: parts << QStringLiteral("fault=0x%1").arg((v >> 8) & 0xFFu, 2, 16, QChar('0')).toUpper();
    }
    return parts.isEmpty() ? QStringLiteral("—") : parts.join(QStringLiteral(", "));
}

// Calibration lock bitmask: IR127 = slots 0..15, IR128 = slots 16..19
// (slot = ch*5 + class). Lists the locked slots as CHx/cy.
static QString lockList(quint16 v, int firstSlot, int count)
{
    QStringList locked;
    for (int i = 0; i < count; ++i)
        if ((v >> i) & 1u) {
            const int slot = firstSlot + i;
            locked << QStringLiteral("CH%1/c%2").arg(slot / 5).arg(slot % 5);
        }
    return locked.isEmpty() ? QStringLiteral("нет") : locked.join(QStringLiteral(" "));
}
QString decodeCalLock(quint16 v)   { return lockList(v, 0, 16); }
QString decodeCalLockHi(quint16 v) { return lockList(v, 16, 4); }

// ---- 12DI map --------------------------------------------------------------
// Mirrors Application/modbus/modbus_app.h of PLCJS_ETH_MODULE_12DI.
QVector<RegEntry> build12DI()
{
    using T = RegEntry;
    QVector<RegEntry> e;

    // Input registers (FC04, read-only).
    for (int i = 0; i < 12; ++i) {
        e.push_back(T{QStringLiteral("DI%1 состояние").arg(i + 1),
                      quint16(i), RegEntry::Input, false, decodeDiState, {}});
    }
    e.push_back(T{QStringLiteral("Версия FW (major)"), 120, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Версия FW (minor)"), 121, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Uptime, с (low)"),  122, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Uptime, с (high)"), 123, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Маска DI (12 бит)"), 124, RegEntry::Input, false, decodeDiMask, {}});
    e.push_back(T{QStringLiteral("Module ID"),         125, RegEntry::Input, false, decodeModuleId, {}});
    e.push_back(T{QStringLiteral("Счётчик сохранений настроек"), 129, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Результат последнего сохранения"), 130, RegEntry::Input, false, decodeSaveResult, {}});

    // Holding registers (FC03/FC06, read/write unless noted).
    e.push_back(T{QStringLiteral("Фильтр DI, мс"),     100, RegEntry::Holding, true, decodeFilterMs, QStringLiteral("10..1000")});
    e.push_back(T{QStringLiteral("Режим LED"),         101, RegEntry::Holding, true, decodeLedMode, QStringLiteral("0=OFF 1=ON 2=SM")});
    e.push_back(T{QStringLiteral("Modbus slave id"),   102, RegEntry::Holding, true, nullptr, QStringLiteral("1..247")});
    e.push_back(T{QStringLiteral("Modbus TCP порт"),   103, RegEntry::Holding, true, nullptr, QStringLiteral(">0")});
    for (int i = 0; i < 4; ++i)
        e.push_back(T{QStringLiteral("IP октет %1").arg(i + 1), quint16(104 + i), RegEntry::Holding, true, nullptr, QStringLiteral("0..255")});
    for (int i = 0; i < 4; ++i)
        e.push_back(T{QStringLiteral("Netmask октет %1").arg(i + 1), quint16(108 + i), RegEntry::Holding, true, nullptr, QStringLiteral("0..255")});
    for (int i = 0; i < 4; ++i)
        e.push_back(T{QStringLiteral("Gateway октет %1").arg(i + 1), quint16(112 + i), RegEntry::Holding, true, nullptr, QStringLiteral("0..255")});
    e.push_back(T{QStringLiteral("Сетевой режим"), 116, RegEntry::Holding, true, decodeNetMode, QStringLiteral("0=static 1=DHCP 2=link-local")});
    e.push_back(T{QStringLiteral("Сохранить (trigger)"),      117, RegEntry::Holding, true, nullptr, QStringLiteral("0xA5A5")});
    e.push_back(T{QStringLiteral("Сервисные команды"), 118, RegEntry::Holding, true, nullptr, QStringLiteral("0xB00B=reboot 0xB007=bootloader 0x8863=сброс switch")});
    e.push_back(T{QStringLiteral("Сброс к заводским (trig.)"), 119, RegEntry::Holding, true, nullptr, QStringLiteral("0xDEAD")});
    e.push_back(T{QStringLiteral("Температура чипа"), 130, RegEntry::Holding, false, decodeDeciCelsius, {}});

    return e;
}

// ---- 12DO map --------------------------------------------------------------
// Mirrors Application/modbus/modbus_app.h of PLCJS_ETH_MODULE_12DQ.
QVector<RegEntry> build12DO()
{
    using T = RegEntry;
    QVector<RegEntry> e;

    // Input registers (FC04, read-only) — output-state echo + info.
    for (int i = 0; i < 12; ++i)
        e.push_back(T{QStringLiteral("DQ%1 состояние (echo)").arg(i + 1),
                      quint16(i), RegEntry::Input, false, decodeDqState, {}});
    e.push_back(T{QStringLiteral("Версия FW (major)"), 120, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Версия FW (minor)"), 121, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Uptime, с (low)"),  122, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Uptime, с (high)"), 123, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Маска DQ (12 бит)"), 124, RegEntry::Input, false, decodeDqMask, {}});
    e.push_back(T{QStringLiteral("Module ID"),         125, RegEntry::Input, false, decodeModuleId, {}});
    e.push_back(T{QStringLiteral("Счётчик сохранений настроек"), 129, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Результат последнего сохранения"), 130, RegEntry::Input, false, decodeSaveResult, {}});

    // Discrete-output control block (holding, read/write).
    e.push_back(T{QStringLiteral("Групповой выход (маска)"), 50, RegEntry::Holding, true, decodeDqMask, QStringLiteral("битовая маска DQ")});
    for (int i = 0; i < 12; ++i)
        e.push_back(T{QStringLiteral("DQ%1 значение").arg(i + 1), quint16(51 + i), RegEntry::Holding, true, decodeDqState, QStringLiteral("0/1")});
    for (int i = 0; i < 12; ++i)
        e.push_back(T{QStringLiteral("DQ%1 режим при потере связи").arg(i + 1), quint16(63 + i), RegEntry::Holding, true, decodeDqLossMode, QStringLiteral("0=HOLD 1=ZERO 2=SAFE")});
    for (int i = 0; i < 12; ++i)
        e.push_back(T{QStringLiteral("DQ%1 безопасное значение").arg(i + 1), quint16(75 + i), RegEntry::Holding, true, decodeDqState, QStringLiteral("0/1")});
    for (int i = 0; i < 12; ++i)
        e.push_back(T{QStringLiteral("DQ%1 таймаут связи").arg(i + 1), quint16(87 + i), RegEntry::Holding, true, decodeDqTimeout, QStringLiteral("×100 мс, 0=сразу")});

    // Common configuration (holding, read/write unless noted).
    e.push_back(T{QStringLiteral("Режим LED"),         101, RegEntry::Holding, true, decodeLedMode, QStringLiteral("0=OFF 1=ON 2=SM")});
    e.push_back(T{QStringLiteral("Modbus slave id"),   102, RegEntry::Holding, true, nullptr, QStringLiteral("1..247")});
    e.push_back(T{QStringLiteral("Modbus TCP порт"),   103, RegEntry::Holding, true, nullptr, QStringLiteral(">0")});
    for (int i = 0; i < 4; ++i)
        e.push_back(T{QStringLiteral("IP октет %1").arg(i + 1), quint16(104 + i), RegEntry::Holding, true, nullptr, QStringLiteral("0..255")});
    for (int i = 0; i < 4; ++i)
        e.push_back(T{QStringLiteral("Netmask октет %1").arg(i + 1), quint16(108 + i), RegEntry::Holding, true, nullptr, QStringLiteral("0..255")});
    for (int i = 0; i < 4; ++i)
        e.push_back(T{QStringLiteral("Gateway октет %1").arg(i + 1), quint16(112 + i), RegEntry::Holding, true, nullptr, QStringLiteral("0..255")});
    e.push_back(T{QStringLiteral("Сетевой режим"), 116, RegEntry::Holding, true, decodeNetMode, QStringLiteral("0=static 1=DHCP 2=link-local")});
    e.push_back(T{QStringLiteral("Сохранить (trigger)"),      117, RegEntry::Holding, true, nullptr, QStringLiteral("0xA5A5")});
    e.push_back(T{QStringLiteral("Сервисные команды"), 118, RegEntry::Holding, true, nullptr, QStringLiteral("0xB00B=reboot 0xB007=bootloader 0x8863=сброс switch")});
    e.push_back(T{QStringLiteral("Сброс к заводским (trig.)"), 119, RegEntry::Holding, true, nullptr, QStringLiteral("0xDEAD")});

    return e;
}

// ---- 4RTD map (HW2.1, ADS1220) ----------------------------------------------
// Mirrors Application/modbus/modbus_app.h of PLCJS_ETH_MODULE_4RTD (fw 2.x).
// Multi-channel quantities are grouped by quantity: 4 consecutive registers
// (or 4 float/int32 pairs) are channels 1..4.
QVector<RegEntry> build4RTD()
{
    using T = RegEntry;
    QVector<RegEntry> e;

    // Compact holding block 0..27: group*4 + ch.
    for (int ch = 0; ch < 4; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 показание int16").arg(ch + 1), quint16(0 + ch), RegEntry::Holding, false, decodeRtdReading, {}});
    for (int ch = 0; ch < 4; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 тип датчика").arg(ch + 1), quint16(4 + ch), RegEntry::Holding, true, decodeRtdType, rtdTypeHint()});
    for (int ch = 0; ch < 4; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 включён").arg(ch + 1), quint16(8 + ch), RegEntry::Holding, true, decodeBool01, QStringLiteral("0/1")});
    for (int ch = 0; ch < 4; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 режим alpha").arg(ch + 1), quint16(12 + ch), RegEntry::Holding, true, decodeAlphaMode, QStringLiteral("0/1")});
    for (int ch = 0; ch < 4; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 custom W100 ×10000").arg(ch + 1), quint16(16 + ch), RegEntry::Holding, true, nullptr, {}});
    for (int ch = 0; ch < 4; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 класс усиления (override)").arg(ch + 1), quint16(20 + ch), RegEntry::Holding, true, decodeCalRange, QStringLiteral("0=auto 1..5=класс 0..4")});
    for (int ch = 0; ch < 4; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 сглаживание (EMA)").arg(ch + 1), quint16(24 + ch), RegEntry::Holding, true, decodeSmoothing, QStringLiteral("0=выкл 1..3")});

    // Readings (input registers 300..339), grouped by quantity.
    for (int ch = 0; ch < 4; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 температура, °C").arg(ch + 1), quint16(300 + ch * 2), RegEntry::Input, false, nullptr, {}, RegEntry::F32});
    for (int ch = 0; ch < 4; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 R калибр., Ом").arg(ch + 1), quint16(308 + ch * 2), RegEntry::Input, false, nullptr, {}, RegEntry::F32});
    for (int ch = 0; ch < 4; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 R сырое, Ом").arg(ch + 1), quint16(316 + ch * 2), RegEntry::Input, false, nullptr, {}, RegEntry::F32});
    for (int ch = 0; ch < 4; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 флаги").arg(ch + 1), quint16(324 + ch), RegEntry::Input, false, decodeRtdFlags, {}});
    for (int ch = 0; ch < 4; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 ADC код (24-bit)").arg(ch + 1), quint16(328 + ch * 2), RegEntry::Input, false, nullptr, {}, RegEntry::I32});
    for (int ch = 0; ch < 4; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 класс усиления").arg(ch + 1), quint16(336 + ch), RegEntry::Input, false, decodeRtdGclass, {}});

    // Global input registers.
    e.push_back(T{QStringLiteral("Версия FW (major)"), 120, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Версия FW (minor)"), 121, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Uptime, с (low)"),  122, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Uptime, с (high)"), 123, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Module ID"),        125, RegEntry::Input, false, decodeModuleId, {}});
    e.push_back(T{QStringLiteral("Температура чипа"),  126, RegEntry::Input, false, decodeDeciCelsius, {}});
    e.push_back(T{QStringLiteral("Блокировка калибровки (слоты 0..15)"), 127, RegEntry::Input, false, decodeCalLock, {}});
    e.push_back(T{QStringLiteral("Блокировка калибровки (слоты 16..19)"), 128, RegEntry::Input, false, decodeCalLockHi, {}});
    e.push_back(T{QStringLiteral("Счётчик сохранений настроек"), 129, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Результат последнего сохранения"), 130, RegEntry::Input, false, decodeSaveResult, {}});

    // Global holding registers.
    e.push_back(T{QStringLiteral("Период опроса RTD, мс"), 100, RegEntry::Holding, true, decodeFilterMs, QStringLiteral("50..5000")});
    e.push_back(T{QStringLiteral("Режим LED"),         101, RegEntry::Holding, true, decodeLedMode, QStringLiteral("0=OFF 1=ON 2=SM")});
    e.push_back(T{QStringLiteral("Modbus slave id"),   102, RegEntry::Holding, true, nullptr, QStringLiteral("1..247")});
    e.push_back(T{QStringLiteral("Modbus TCP порт"),   103, RegEntry::Holding, true, nullptr, QStringLiteral(">0")});
    for (int i = 0; i < 4; ++i)
        e.push_back(T{QStringLiteral("IP октет %1").arg(i + 1), quint16(104 + i), RegEntry::Holding, true, nullptr, QStringLiteral("0..255")});
    for (int i = 0; i < 4; ++i)
        e.push_back(T{QStringLiteral("Netmask октет %1").arg(i + 1), quint16(108 + i), RegEntry::Holding, true, nullptr, QStringLiteral("0..255")});
    for (int i = 0; i < 4; ++i)
        e.push_back(T{QStringLiteral("Gateway октет %1").arg(i + 1), quint16(112 + i), RegEntry::Holding, true, nullptr, QStringLiteral("0..255")});
    e.push_back(T{QStringLiteral("Сетевой режим"), 116, RegEntry::Holding, true, decodeNetMode, QStringLiteral("0=static 1=DHCP 2=link-local")});
    e.push_back(T{QStringLiteral("Сохранить (trigger)"),      117, RegEntry::Holding, true, nullptr, QStringLiteral("0xA5A5")});
    e.push_back(T{QStringLiteral("Сервисные команды (trigger)"), 118, RegEntry::Holding, true, nullptr, QStringLiteral("0xB00B reboot / 0xB007 boot / 0x8863 KSZ reset")});
    e.push_back(T{QStringLiteral("Сброс к заводским (trig.)"), 119, RegEntry::Holding, true, nullptr, QStringLiteral("0xDEAD")});
    e.push_back(T{QStringLiteral("Температура чипа (HR)"), 130, RegEntry::Holding, false, decodeDeciCelsius, {}});
    e.push_back(T{QStringLiteral("Калибровка: COMMIT"), 131, RegEntry::Holding, true, nullptr, QStringLiteral("0xCA00|slot = 51712+slot, slot=ch*5+class (0..19), НЕОБРАТИМО")});
    e.push_back(T{QStringLiteral("Калибровка: ERASE ARM"), 132, RegEntry::Holding, true, nullptr, QStringLiteral("0xC1A5")});

    // Calibration coefficients (holding float32, base 540 + ch*20 + class*4).
    for (int ch = 0; ch < 4; ++ch) {
        for (int cls = 0; cls < 5; ++cls) {
            const quint16 b = quint16(540 + ch * 20 + cls * 4);
            e.push_back(T{QStringLiteral("Кан.%1 gain класс %2").arg(ch + 1).arg(cls),   quint16(b + 0), RegEntry::Holding, true, nullptr, QStringLiteral("float"), RegEntry::F32});
            e.push_back(T{QStringLiteral("Кан.%1 offset класс %2").arg(ch + 1).arg(cls), quint16(b + 2), RegEntry::Holding, true, nullptr, QStringLiteral("float"), RegEntry::F32});
        }
    }

    // Nominal reference resistor (holding float32).
    e.push_back(T{QStringLiteral("RREF ном., Ом"), 620, RegEntry::Holding, true, nullptr, QStringLiteral("float, 2000.0"), RegEntry::F32});

    return e;
}

// ---- 8AIC map (8x 4-20 mA, two ADS1220) -------------------------------------
// Mirrors Application/modbus/modbus_app.h of PLCJS_ETH_MODULE_8AIC (fw 1.2+).
// Multi-channel quantities are grouped by quantity: 8 consecutive registers
// (or 8 float/int32 pairs) are channels 1..8.
// Reading is scaled onto the channel's [low, high] thresholds (HR 8..23), so
// only the percent of span can be decoded without knowing them.
QString decodeAicReading(quint16 v)
{
    const qint16 s = qint16(v);
    if (s == -32768) return QStringLiteral("FAULT");
    if (s == 0)      return QStringLiteral("0 (выкл / нижний порог)");
    return QStringLiteral("%1 % шкалы").arg(double(s) / 32767.0 * 100.0, 0, 'f', 2);
}

QString decodeAicMicroamps(quint16 v)
{
    return QStringLiteral("%1 mA").arg(double(v) / 1000.0, 0, 'f', 3);
}

QString decodeAicRate(quint16 v)
{
    switch (v) {
    case 0: return QStringLiteral("20 SPS + FIR 50/60 Гц");
    case 1: return QStringLiteral("90 SPS");
    case 2: return QStringLiteral("330 SPS");
    default: return QStringLiteral("?");
    }
}

QString decodeAicFlags(quint16 v)
{
    QStringList parts;
    if (v & 0x0001u) parts << QStringLiteral("enabled");
    if (v & 0x0002u) parts << QStringLiteral("valid");
    if (v & 0x0004u) parts << QStringLiteral("FAULT");
    switch ((v >> 8) & 0xFFu) {
    case 0: break;
    case 1: parts << QStringLiteral("обрыв (< 3.6 mA)"); break;
    case 2: parts << QStringLiteral("перегрузка (> 21 mA)"); break;
    case 3: parts << QStringLiteral("АЦП не отвечает"); break;
    default: parts << QStringLiteral("fault=0x%1").arg((v >> 8) & 0xFFu, 2, 16, QChar('0')).toUpper();
    }
    return parts.isEmpty() ? QStringLiteral("—") : parts.join(QStringLiteral(", "));
}

QString decodeAicCalLock(quint16 v)
{
    QStringList locked;
    for (int ch = 0; ch < 8; ++ch)
        if ((v >> ch) & 1u) locked << QStringLiteral("CH%1").arg(ch + 1);
    return locked.isEmpty() ? QStringLiteral("нет") : locked.join(QStringLiteral(" "));
}

QVector<RegEntry> build8AIC()
{
    using T = RegEntry;
    QVector<RegEntry> e;

    // Compact holding block 0..47: group*8 + ch.
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 показание int16 (0..32767 = порог↓..порог↑)").arg(ch + 1), quint16(0 + ch), RegEntry::Holding, false, decodeAicReading, {}});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 нижний порог шкалы, мкА").arg(ch + 1), quint16(8 + ch), RegEntry::Holding, true, decodeAicMicroamps, QStringLiteral("0..25000, < верхнего (деф. 4000)")});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 верхний порог шкалы, мкА").arg(ch + 1), quint16(16 + ch), RegEntry::Holding, true, decodeAicMicroamps, QStringLiteral("..25000, > нижнего (деф. 20000)")});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 включён").arg(ch + 1), quint16(24 + ch), RegEntry::Holding, true, decodeBool01, QStringLiteral("0/1")});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 сглаживание (EMA)").arg(ch + 1), quint16(32 + ch), RegEntry::Holding, true, decodeSmoothing, QStringLiteral("0=выкл 1..3")});

    // Readings (input registers 300..355), grouped by quantity.
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 ток, mA").arg(ch + 1), quint16(300 + ch * 2), RegEntry::Input, false, nullptr, {}, RegEntry::F32});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 ток сырой, mA").arg(ch + 1), quint16(316 + ch * 2), RegEntry::Input, false, nullptr, {}, RegEntry::F32});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 флаги").arg(ch + 1), quint16(332 + ch), RegEntry::Input, false, decodeAicFlags, {}});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 ADC код (24-bit)").arg(ch + 1), quint16(340 + ch * 2), RegEntry::Input, false, nullptr, {}, RegEntry::I32});

    // Global input registers.
    e.push_back(T{QStringLiteral("Версия FW (major)"), 120, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Версия FW (minor)"), 121, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Uptime, с (low)"),  122, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Uptime, с (high)"), 123, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Module ID"),        125, RegEntry::Input, false, decodeModuleId, {}});
    e.push_back(T{QStringLiteral("Температура чипа"),  126, RegEntry::Input, false, decodeDeciCelsius, {}});
    e.push_back(T{QStringLiteral("Блокировка калибровки"), 127, RegEntry::Input, false, decodeAicCalLock, {}});
    e.push_back(T{QStringLiteral("Счётчик сохранений настроек"), 129, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Результат последнего сохранения"), 130, RegEntry::Input, false, decodeSaveResult, {}});

    // Global holding registers.
    e.push_back(T{QStringLiteral("Период опроса, мс"), 100, RegEntry::Holding, true, decodeFilterMs, QStringLiteral("50..5000")});
    e.push_back(T{QStringLiteral("Режим LED"),         101, RegEntry::Holding, true, decodeLedMode, QStringLiteral("0=OFF 1=ON 2=SM")});
    e.push_back(T{QStringLiteral("Modbus slave id"),   102, RegEntry::Holding, true, nullptr, QStringLiteral("1..247")});
    e.push_back(T{QStringLiteral("Modbus TCP порт"),   103, RegEntry::Holding, true, nullptr, QStringLiteral(">0")});
    for (int i = 0; i < 4; ++i)
        e.push_back(T{QStringLiteral("IP октет %1").arg(i + 1), quint16(104 + i), RegEntry::Holding, true, nullptr, QStringLiteral("0..255")});
    for (int i = 0; i < 4; ++i)
        e.push_back(T{QStringLiteral("Netmask октет %1").arg(i + 1), quint16(108 + i), RegEntry::Holding, true, nullptr, QStringLiteral("0..255")});
    for (int i = 0; i < 4; ++i)
        e.push_back(T{QStringLiteral("Gateway октет %1").arg(i + 1), quint16(112 + i), RegEntry::Holding, true, nullptr, QStringLiteral("0..255")});
    e.push_back(T{QStringLiteral("Сетевой режим"), 116, RegEntry::Holding, true, decodeNetMode, QStringLiteral("0=static 1=DHCP 2=link-local")});
    e.push_back(T{QStringLiteral("Сохранить (trigger)"),      117, RegEntry::Holding, true, nullptr, QStringLiteral("0xA5A5")});
    e.push_back(T{QStringLiteral("Сервисные команды (trigger)"), 118, RegEntry::Holding, true, nullptr, QStringLiteral("0xB00B reboot / 0xB007 boot / 0x8863 KSZ reset")});
    e.push_back(T{QStringLiteral("Сброс к заводским (trig.)"), 119, RegEntry::Holding, true, nullptr, QStringLiteral("0xDEAD")});
    e.push_back(T{QStringLiteral("Температура чипа (HR)"), 130, RegEntry::Holding, false, decodeDeciCelsius, {}});
    e.push_back(T{QStringLiteral("Калибровка: COMMIT"), 131, RegEntry::Holding, true, nullptr, QStringLiteral("0xCA00|ch = 51712+ch (0..7), НЕОБРАТИМО")});
    e.push_back(T{QStringLiteral("Калибровка: ERASE ARM"), 132, RegEntry::Holding, true, nullptr, QStringLiteral("0xC1A5")});
    e.push_back(T{QStringLiteral("Скорость АЦП"), 133, RegEntry::Holding, true, decodeAicRate, QStringLiteral("0=20SPS+FIR 1=90SPS 2=330SPS")});

    // Calibration coefficients (holding float32, base 540 + ch*4).
    for (int ch = 0; ch < 8; ++ch) {
        const quint16 b = quint16(540 + ch * 4);
        e.push_back(T{QStringLiteral("Кан.%1 gain").arg(ch + 1),       quint16(b + 0), RegEntry::Holding, true, nullptr, QStringLiteral("float"), RegEntry::F32});
        e.push_back(T{QStringLiteral("Кан.%1 offset, mA").arg(ch + 1), quint16(b + 2), RegEntry::Holding, true, nullptr, QStringLiteral("float"), RegEntry::F32});
    }

    // Nominal shunt / reference (holding float32).
    e.push_back(T{QStringLiteral("R_shunt ном., Ом"), 620, RegEntry::Holding, true, nullptr, QStringLiteral("float, 82.5 (HW 1.0)"), RegEntry::F32});
    e.push_back(T{QStringLiteral("V_REF ном., В"),    622, RegEntry::Holding, true, nullptr, QStringLiteral("float, 2.048"), RegEntry::F32});

    return e;
}

// ---- 8AOC map (8x 0-20 mA outputs, DAC80508 + XTR111) -------------------------
// Mirrors Application/modbus/modbus_app.h of PLCJS_ETH_MODULE_8AOC (fw 1.x).
QString decodeAocSetpoint(quint16 v)
{
    const qint16 s = qint16(v);
    return QStringLiteral("%1 % шкалы").arg(double(s) / 32767.0 * 100.0, 0, 'f', 2);
}

QString decodeAocLossMode(quint16 v)
{
    switch (v) {
    case 0: return QStringLiteral("HOLD");
    case 1: return QStringLiteral("SAFE (→ safe-значение)");
    case 2: return QStringLiteral("OFF");
    default: return QStringLiteral("?");
    }
}

QString decodeAocFlags(quint16 v)
{
    QStringList parts;
    if (v & 0x0001u) parts << QStringLiteral("enabled");
    if (v & 0x0002u) parts << QStringLiteral("output ON");
    if (v & 0x0004u) parts << QStringLiteral("FAULT");
    if (v & 0x0008u) parts << QStringLiteral("COMMS-LOSS");
    switch ((v >> 8) & 0xFFu) {
    case 0: break;
    case 1: parts << QStringLiteral("EF: обрыв петли / диапазон / перегрев"); break;
    case 2: parts << QStringLiteral("расширитель не отвечает"); break;
    case 3: parts << QStringLiteral("ЦАП не отвечает"); break;
    case 4: parts << QStringLiteral("питание петли выключено"); break;
    default: parts << QStringLiteral("fault=0x%1").arg((v >> 8) & 0xFFu, 2, 16, QChar('0')).toUpper();
    }
    return parts.isEmpty() ? QStringLiteral("—") : parts.join(QStringLiteral(", "));
}

QString decodeAocTimeout(quint16 v)
{
    return v == 0 ? QStringLiteral("выкл") : QStringLiteral("%1 с").arg(double(v) / 10.0, 0, 'f', 1);
}

QVector<RegEntry> build8AOC()
{
    using T = RegEntry;
    QVector<RegEntry> e;

    // Compact holding block 0..55: group*8 + ch.
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 уставка int16 (0..32767 = порог↓..порог↑)").arg(ch + 1), quint16(0 + ch), RegEntry::Holding, true, decodeAocSetpoint, QStringLiteral("0..32767")});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 нижний порог шкалы, мкА").arg(ch + 1), quint16(8 + ch), RegEntry::Holding, true, decodeAicMicroamps, QStringLiteral("0..22000, < верхнего (деф. 4000)")});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 верхний порог шкалы, мкА").arg(ch + 1), quint16(16 + ch), RegEntry::Holding, true, decodeAicMicroamps, QStringLiteral("..22000, > нижнего (деф. 20000)")});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 включён").arg(ch + 1), quint16(24 + ch), RegEntry::Holding, true, decodeBool01, QStringLiteral("0/1")});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 режим при потере связи").arg(ch + 1), quint16(32 + ch), RegEntry::Holding, true, decodeAocLossMode, QStringLiteral("0=HOLD 1=SAFE 2=OFF")});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 safe-значение, мкА").arg(ch + 1), quint16(40 + ch), RegEntry::Holding, true, decodeAicMicroamps, QStringLiteral("0..22000")});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 уставка, мкА").arg(ch + 1), quint16(48 + ch), RegEntry::Holding, true, decodeAicMicroamps, QStringLiteral("0..22000")});

    // Status (input registers 300..333).
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 командуемый ток, mA").arg(ch + 1), quint16(300 + ch * 2), RegEntry::Input, false, nullptr, {}, RegEntry::F32});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 флаги").arg(ch + 1), quint16(316 + ch), RegEntry::Input, false, decodeAocFlags, {}});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 код ЦАП").arg(ch + 1), quint16(324 + ch), RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Питание петли включено"), 332, RegEntry::Input, false, decodeBool01, {}});
    e.push_back(T{QStringLiteral("Потеря связи активна"), 333, RegEntry::Input, false, decodeBool01, {}});

    // Global input registers.
    e.push_back(T{QStringLiteral("Версия FW (major)"), 120, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Версия FW (minor)"), 121, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Uptime, с (low)"),  122, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Uptime, с (high)"), 123, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Module ID"),        125, RegEntry::Input, false, decodeModuleId, {}});
    e.push_back(T{QStringLiteral("Температура чипа"),  126, RegEntry::Input, false, decodeDeciCelsius, {}});
    e.push_back(T{QStringLiteral("Блокировка калибровки"), 127, RegEntry::Input, false, decodeAicCalLock, {}});
    e.push_back(T{QStringLiteral("Счётчик сохранений настроек"), 129, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Результат последнего сохранения"), 130, RegEntry::Input, false, decodeSaveResult, {}});

    // Global holding registers.
    e.push_back(T{QStringLiteral("Таймаут потери связи, ×100 мс"), 100, RegEntry::Holding, true, decodeAocTimeout, QStringLiteral("0=выкл, 1..6000 (деф. 50)")});
    e.push_back(T{QStringLiteral("Режим LED"),         101, RegEntry::Holding, true, decodeLedMode, QStringLiteral("0=OFF 1=ON 2=SM")});
    e.push_back(T{QStringLiteral("Modbus slave id"),   102, RegEntry::Holding, true, nullptr, QStringLiteral("1..247")});
    e.push_back(T{QStringLiteral("Modbus TCP порт"),   103, RegEntry::Holding, true, nullptr, QStringLiteral(">0")});
    for (int i = 0; i < 4; ++i)
        e.push_back(T{QStringLiteral("IP октет %1").arg(i + 1), quint16(104 + i), RegEntry::Holding, true, nullptr, QStringLiteral("0..255")});
    for (int i = 0; i < 4; ++i)
        e.push_back(T{QStringLiteral("Netmask октет %1").arg(i + 1), quint16(108 + i), RegEntry::Holding, true, nullptr, QStringLiteral("0..255")});
    for (int i = 0; i < 4; ++i)
        e.push_back(T{QStringLiteral("Gateway октет %1").arg(i + 1), quint16(112 + i), RegEntry::Holding, true, nullptr, QStringLiteral("0..255")});
    e.push_back(T{QStringLiteral("Сетевой режим"), 116, RegEntry::Holding, true, decodeNetMode, QStringLiteral("0=static 1=DHCP 2=link-local")});
    e.push_back(T{QStringLiteral("Сохранить (trigger)"),      117, RegEntry::Holding, true, nullptr, QStringLiteral("0xA5A5 (+ уставки как power-on)")});
    e.push_back(T{QStringLiteral("Сервисные команды (trigger)"), 118, RegEntry::Holding, true, nullptr, QStringLiteral("0xB00B reboot / 0xB007 boot / 0x8863 KSZ / 0xA0FF analog power-cycle")});
    e.push_back(T{QStringLiteral("Сброс к заводским (trig.)"), 119, RegEntry::Holding, true, nullptr, QStringLiteral("0xDEAD")});
    e.push_back(T{QStringLiteral("Температура чипа (HR)"), 130, RegEntry::Holding, false, decodeDeciCelsius, {}});
    e.push_back(T{QStringLiteral("Калибровка: COMMIT"), 131, RegEntry::Holding, true, nullptr, QStringLiteral("0xCA00|ch = 51712+ch (0..7), НЕОБРАТИМО")});
    e.push_back(T{QStringLiteral("Калибровка: ERASE ARM"), 132, RegEntry::Holding, true, nullptr, QStringLiteral("0xC1A5")});
    e.push_back(T{QStringLiteral("Период опроса EF, мс"), 133, RegEntry::Holding, true, decodeFilterMs, QStringLiteral("20..5000")});

    // Calibration coefficients (holding float32, base 540 + ch*4).
    for (int ch = 0; ch < 8; ++ch) {
        const quint16 b = quint16(540 + ch * 4);
        e.push_back(T{QStringLiteral("Кан.%1 gain").arg(ch + 1),       quint16(b + 0), RegEntry::Holding, true, nullptr, QStringLiteral("float"), RegEntry::F32});
        e.push_back(T{QStringLiteral("Кан.%1 offset, mA").arg(ch + 1), quint16(b + 2), RegEntry::Holding, true, nullptr, QStringLiteral("float"), RegEntry::F32});
    }

    // Nominal R_SET / V_REF (holding float32).
    e.push_back(T{QStringLiteral("R_SET ном., Ом"), 620, RegEntry::Holding, true, nullptr, QStringLiteral("float, 1100.0"), RegEntry::F32});
    e.push_back(T{QStringLiteral("V_REF ном., В"),  622, RegEntry::Holding, true, nullptr, QStringLiteral("float, 2.5"), RegEntry::F32});

    return e;
}

// ---- 8UAI map (8 universal analog inputs, ADS8688 + key chain) ---------------
// Mirrors Application/modbus/modbus_app.h of PLCJS_ETH_MODULE_8UAI (fw 1.1).
// The RTD/KTY table bodies (1000 + ch*128, 512 floats) are not listed: the
// Online tab reads row by row, so they would slow every poll cycle. Use the
// free-address mode for them (write the points with "точек" = 0, then set the
// point count).
QString decodeUaiMode(quint16 v)
{
    static const char *kNames[] = {
        "OFF", "V 0-10", "V 2-10", "I 0-20", "I 4-20",
        "PT1000", "KTY (таблица)", "RTD таблица", "NTC", "DI",
    };
    return v < (sizeof(kNames) / sizeof(kNames[0])) ? QString::fromUtf8(kNames[v]) : QStringLiteral("?");
}

QString decodeUaiReading(quint16 v)
{
    const qint16 s = qint16(v);
    if (s == -32768) return QStringLiteral("нет данных");
    return QStringLiteral("%1 (0.1 °C / мВ / мкА / 0-1 по режиму)").arg(s);
}

QString decodeNtcModel(quint16 v)
{
    switch (v) {
    case 0: return QStringLiteral("B-параметр");
    case 1: return QStringLiteral("Стейнхарт–Харт");
    default: return QStringLiteral("?");
    }
}

QString decodeUaiStatus(quint16 v)
{
    static const char *kBits[] = {
        "NO_DATA", "OVERRANGE", "UNDERRANGE", "WIRE_BREAK", "SHORT", "OVERLOAD",
        "EXT_VOLTAGE", "LOCKED", "NEG_INPUT", "ADC_CLIP", "OUT_OF_TABLE",
        "CONFIG_ERR", "ADC_FAIL", "INTERNAL", "OFF",
    };
    QStringList parts;
    for (int i = 0; i < 15; ++i)
        if ((v >> i) & 1u) parts << QString::fromUtf8(kBits[i]);
    return parts.isEmpty() ? QStringLiteral("OK") : parts.join(QStringLiteral(", "));
}

QString decodeUaiState(quint16 v)
{
    static const char *kNames[] = { "OFF", "PRECHECK", "READY", "RUN", "RETRY", "LOCKED", "ADC_FAIL" };
    return v < 7 ? QString::fromUtf8(kNames[v]) : QStringLiteral("?");
}

QString decodeUaiModuleFlags(quint16 v)
{
    QStringList parts;
    if (v & 0x0001u) parts << QStringLiteral("ADC_FAIL");
    if (v & 0x0002u) parts << QStringLiteral("CONFIG_ERR");
    if (v & 0x0004u) parts << QStringLiteral("опрос идёт");
    if (v & 0x0008u) parts << QStringLiteral("watchdog 25 мс");
    if (v & 0x0010u) parts << QStringLiteral("внутренняя ошибка");
    return parts.isEmpty() ? QStringLiteral("—") : parts.join(QStringLiteral(", "));
}

QVector<RegEntry> build8UAI()
{
    using T = RegEntry;
    QVector<RegEntry> e;

    // Compact holding block 0..63: group*8 + ch.
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 показание int16").arg(ch + 1), quint16(0 + ch), RegEntry::Holding, false, decodeUaiReading, {}});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 режим").arg(ch + 1), quint16(8 + ch), RegEntry::Holding, true, decodeUaiMode, QStringLiteral("0..9, смена режима = перезапуск канала через PRECHECK")});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 фильтр EMA, мс").arg(ch + 1), quint16(16 + ch), RegEntry::Holding, true, decodeFilterMs, QStringLiteral("0 = выкл")});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 R линии, мОм").arg(ch + 1), quint16(24 + ch), RegEntry::Holding, true, nullptr, QStringLiteral("оба провода, 0..65535")});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 модель NTC").arg(ch + 1), quint16(32 + ch), RegEntry::Holding, true, decodeNtcModel, QStringLiteral("0=B 1=SH")});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 DI порог «1», Ом").arg(ch + 1), quint16(40 + ch), RegEntry::Holding, true, nullptr, QStringLiteral("< порога «0» (деф. 1000)")});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 DI порог «0», Ом").arg(ch + 1), quint16(48 + ch), RegEntry::Holding, true, nullptr, QStringLiteral("> порога «1» (деф. 5000)")});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 точек таблицы RTD/KTY").arg(ch + 1), quint16(56 + ch), RegEntry::Holding, true, nullptr, QStringLiteral("0..32; таблица: свободный режим, 1000+ch*128")});

    // Readings (input registers 300..363), grouped by quantity.
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 значение").arg(ch + 1), quint16(300 + ch * 2), RegEntry::Input, false, nullptr, {}, RegEntry::F32});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 raw (Ом / В / мА)").arg(ch + 1), quint16(316 + ch * 2), RegEntry::Input, false, nullptr, {}, RegEntry::F32});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 статус").arg(ch + 1), quint16(332 + ch), RegEntry::Input, false, decodeUaiStatus, {}});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 счётчик обновлений").arg(ch + 1), quint16(340 + ch), RegEntry::Input, false, nullptr, {}});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 срабатываний защиты").arg(ch + 1), quint16(348 + ch), RegEntry::Input, false, nullptr, {}});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 состояние").arg(ch + 1), quint16(356 + ch), RegEntry::Input, false, decodeUaiState, {}});

    // Global input registers.
    e.push_back(T{QStringLiteral("Версия FW (major)"), 120, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Версия FW (minor)"), 121, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Uptime, с (low)"),  122, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Uptime, с (high)"), 123, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Module ID"),        125, RegEntry::Input, false, decodeModuleId, {}});
    e.push_back(T{QStringLiteral("Температура чипа"),  126, RegEntry::Input, false, decodeDeciCelsius, {}});
    e.push_back(T{QStringLiteral("Флаги модуля"),      127, RegEntry::Input, false, decodeUaiModuleFlags, {}});
    e.push_back(T{QStringLiteral("Отсчётов на канал за фазу"), 128, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Счётчик сохранений настроек"), 129, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Результат последнего сохранения"), 130, RegEntry::Input, false, decodeSaveResult, {}});

    // Global holding registers.
    e.push_back(T{QStringLiteral("Режим LED"),         101, RegEntry::Holding, true, decodeLedMode, QStringLiteral("0=OFF 1=ON 2=SM")});
    e.push_back(T{QStringLiteral("Modbus slave id"),   102, RegEntry::Holding, true, nullptr, QStringLiteral("1..247")});
    e.push_back(T{QStringLiteral("Modbus TCP порт"),   103, RegEntry::Holding, true, nullptr, QStringLiteral(">0")});
    for (int i = 0; i < 4; ++i)
        e.push_back(T{QStringLiteral("IP октет %1").arg(i + 1), quint16(104 + i), RegEntry::Holding, true, nullptr, QStringLiteral("0..255")});
    for (int i = 0; i < 4; ++i)
        e.push_back(T{QStringLiteral("Netmask октет %1").arg(i + 1), quint16(108 + i), RegEntry::Holding, true, nullptr, QStringLiteral("0..255")});
    for (int i = 0; i < 4; ++i)
        e.push_back(T{QStringLiteral("Gateway октет %1").arg(i + 1), quint16(112 + i), RegEntry::Holding, true, nullptr, QStringLiteral("0..255")});
    e.push_back(T{QStringLiteral("Сетевой режим"), 116, RegEntry::Holding, true, decodeNetMode, QStringLiteral("0=static 1=DHCP 2=link-local")});
    e.push_back(T{QStringLiteral("Сохранить (trigger)"),      117, RegEntry::Holding, true, nullptr, QStringLiteral("0xA5A5")});
    e.push_back(T{QStringLiteral("Сервисные команды (trigger)"), 118, RegEntry::Holding, true, nullptr, QStringLiteral("0xB00B reboot / 0xB007 boot / 0x8863 KSZ reset")});
    e.push_back(T{QStringLiteral("Сброс к заводским (trig.)"), 119, RegEntry::Holding, true, nullptr, QStringLiteral("0xDEAD")});
    e.push_back(T{QStringLiteral("Температура чипа (HR)"), 130, RegEntry::Holding, false, decodeDeciCelsius, {}});
    e.push_back(T{QStringLiteral("Команда канала"), 131, RegEntry::Holding, true, nullptr,
                  QStringLiteral("0xA100+ch = %1+ch UNLOCK  |  0xA200+ch = %2+ch RESTART  |  0xA300 = %3 APPLY (ch 0..7)")
                      .arg(0xA100).arg(0xA200).arg(0xA300)});
    e.push_back(T{QStringLiteral("Частота сети, Гц"), 133, RegEntry::Holding, true, nullptr, QStringLiteral("50 / 60")});
    e.push_back(T{QStringLiteral("T_BLANK, мкс"),     134, RegEntry::Holding, true, nullptr, QStringLiteral("200..10000 (деф. 1500)")});

    // Per-channel float parameters (holding float32, base 540 + ch*16).
    static const char *kFloatNames[] = {
        "Pt R0, Ом", "NTC R25, Ом", "NTC B, K", "NTC SH a", "NTC SH b", "NTC SH c",
        "шкала: нижнее значение", "шкала: верхнее значение",
    };
    for (int ch = 0; ch < 8; ++ch)
        for (int i = 0; i < 8; ++i)
            e.push_back(T{QStringLiteral("Кан.%1 %2").arg(ch + 1).arg(QString::fromUtf8(kFloatNames[i])),
                          quint16(540 + ch * 16 + i * 2), RegEntry::Holding, true, nullptr,
                          i >= 6 ? QStringLiteral("float; V/I, нижнее = верхнее -> физ. единицы") : QStringLiteral("float"),
                          RegEntry::F32});

    // Service: input-node model and diagnostic thresholds (holding float32).
    static const char *kModel[] = {
        "V_REF, В", "R_REF, Ом", "R_DS1, Ом", "R_SH, Ом", "R_DS2, Ом", "R_7, Ом", "R_IN, Ом",
        "V_B ±10.24 В", "V_B ±5.12 В", "V_B ±2.56 В", "V_B 0..10.24 В", "V_B 0..5.12 В",
    };
    for (int i = 0; i < 12; ++i)
        e.push_back(T{QStringLiteral("Сервис: %1").arg(QString::fromUtf8(kModel[i])), quint16(700 + i * 2),
                      RegEntry::Holding, true, nullptr, QStringLiteral("float"), RegEntry::F32});
    static const char *kDiag[] = {
        "RTD обрыв, Ом", "RTD КЗ, Ом", "NTC обрыв, Ом", "NTC КЗ, Ом", "V2-10 обрыв, В",
        "V превышение, В", "V отрицательное, В", "I4-20 обрыв, мА", "I превышение, мА",
    };
    for (int i = 0; i < 9; ++i)
        e.push_back(T{QStringLiteral("Диагностика: %1").arg(QString::fromUtf8(kDiag[i])), quint16(730 + i * 2),
                      RegEntry::Holding, true, nullptr, QStringLiteral("float"), RegEntry::F32});

    return e;
}

// ---- 8AIV map (8 isolated voltage inputs, ADS8688) ---------------------------
// Mirrors Application/modbus/modbus_app.h of PLCJS_ETH_MODULE_8AIV (fw 1.0).
QString decodeAivMode(quint16 v)
{
    static const char *kNames[] = { "OFF", "V 0-10", "V 2-10", "V 0-5", "V ±10", "V ±5" };
    return v < (sizeof(kNames) / sizeof(kNames[0])) ? QString::fromUtf8(kNames[v]) : QStringLiteral("?");
}

QString decodeAivReading(quint16 v)
{
    const qint16 s = qint16(v);
    if (s == -32768) return QStringLiteral("нет данных");
    return QStringLiteral("%1 мВ").arg(s);
}

QString decodeAivStatus(quint16 v)
{
    static const char *kBits[] = {
        "NO_DATA", "OVERRANGE", "UNDERRANGE", "WIRE_BREAK", "ADC_CLIP",
        "CONFIG_ERR", "ADC_FAIL", "OFF",
    };
    QStringList parts;
    for (int i = 0; i < 8; ++i)
        if ((v >> i) & 1u) parts << QString::fromUtf8(kBits[i]);
    return parts.isEmpty() ? QStringLiteral("OK") : parts.join(QStringLiteral(", "));
}

QString decodeAivState(quint16 v)
{
    static const char *kNames[] = { "OFF", "SETTLE", "RUN", "ADC_FAIL" };
    return v < 4 ? QString::fromUtf8(kNames[v]) : QStringLiteral("?");
}

QString decodeAivModuleFlags(quint16 v)
{
    QStringList parts;
    if (v & 0x0001u) parts << QStringLiteral("ADC_FAIL");
    if (v & 0x0002u) parts << QStringLiteral("CONFIG_ERR");
    if (v & 0x0004u) parts << QStringLiteral("опрос идёт");
    if (v & 0x0008u) parts << QStringLiteral("ошибка регистра диапазона");
    if (v & 0x0010u) parts << QStringLiteral("переполнение слота");
    return parts.isEmpty() ? QStringLiteral("—") : parts.join(QStringLiteral(", "));
}

void appendAnalogGlobals(QVector<RegEntry> &e)
{
    using T = RegEntry;
    // Global input registers.
    e.push_back(T{QStringLiteral("Версия FW (major)"), 120, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Версия FW (minor)"), 121, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Uptime, с (low)"),  122, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Uptime, с (high)"), 123, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Module ID"),        125, RegEntry::Input, false, decodeModuleId, {}});
    e.push_back(T{QStringLiteral("Температура чипа"),  126, RegEntry::Input, false, decodeDeciCelsius, {}});
    e.push_back(T{QStringLiteral("Счётчик сохранений настроек"), 129, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Результат последнего сохранения"), 130, RegEntry::Input, false, decodeSaveResult, {}});

    // Global holding registers.
    e.push_back(T{QStringLiteral("Режим LED"),         101, RegEntry::Holding, true, decodeLedMode, QStringLiteral("0=OFF 1=ON 2=SM")});
    e.push_back(T{QStringLiteral("Modbus slave id"),   102, RegEntry::Holding, true, nullptr, QStringLiteral("1..247")});
    e.push_back(T{QStringLiteral("Modbus TCP порт"),   103, RegEntry::Holding, true, nullptr, QStringLiteral(">0")});
    for (int i = 0; i < 4; ++i)
        e.push_back(T{QStringLiteral("IP октет %1").arg(i + 1), quint16(104 + i), RegEntry::Holding, true, nullptr, QStringLiteral("0..255")});
    for (int i = 0; i < 4; ++i)
        e.push_back(T{QStringLiteral("Netmask октет %1").arg(i + 1), quint16(108 + i), RegEntry::Holding, true, nullptr, QStringLiteral("0..255")});
    for (int i = 0; i < 4; ++i)
        e.push_back(T{QStringLiteral("Gateway октет %1").arg(i + 1), quint16(112 + i), RegEntry::Holding, true, nullptr, QStringLiteral("0..255")});
    e.push_back(T{QStringLiteral("Сетевой режим"), 116, RegEntry::Holding, true, decodeNetMode, QStringLiteral("0=static 1=DHCP 2=link-local")});
    e.push_back(T{QStringLiteral("Сохранить (trigger)"),      117, RegEntry::Holding, true, nullptr, QStringLiteral("0xA5A5")});
    e.push_back(T{QStringLiteral("Сервисные команды (trigger)"), 118, RegEntry::Holding, true, nullptr, QStringLiteral("0xB00B reboot / 0xB007 boot / 0x8863 KSZ reset")});
    e.push_back(T{QStringLiteral("Сброс к заводским (trig.)"), 119, RegEntry::Holding, true, nullptr, QStringLiteral("0xDEAD")});
    e.push_back(T{QStringLiteral("Температура чипа (HR)"), 130, RegEntry::Holding, false, decodeDeciCelsius, {}});
}

QVector<RegEntry> build8AIV()
{
    using T = RegEntry;
    QVector<RegEntry> e;

    // Compact holding block 0..23: group*8 + ch.
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 показание int16").arg(ch + 1), quint16(0 + ch), RegEntry::Holding, false, decodeAivReading, {}});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 режим").arg(ch + 1), quint16(8 + ch), RegEntry::Holding, true, decodeAivMode, QStringLiteral("0..5, смена режима = один новый цикл измерения")});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 фильтр EMA, мс").arg(ch + 1), quint16(16 + ch), RegEntry::Holding, true, decodeFilterMs, QStringLiteral("0 = выкл")});

    // Per-channel float32 parameters, grouped by quantity (24..87).
    static const char *kFloatNames[] = {
        "калибровка: усиление", "калибровка: смещение, В", "шкала: нижнее значение", "шкала: верхнее значение",
    };
    static const char *kFloatHints[] = {
        "float, деф. 1.0 (0.5..2.0)", "float, деф. 0.0 (±1 В)",
        "float; нижнее = верхнее -> вольты", "float; нижнее = верхнее -> вольты",
    };
    for (int g = 0; g < 4; ++g)
        for (int ch = 0; ch < 8; ++ch)
            e.push_back(T{QStringLiteral("Кан.%1 %2").arg(ch + 1).arg(QString::fromUtf8(kFloatNames[g])),
                          quint16(24 + g * 16 + ch * 2), RegEntry::Holding, true, nullptr,
                          QString::fromUtf8(kFloatHints[g]), RegEntry::F32});

    // Readings (input registers 300..411), grouped by quantity.
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 значение").arg(ch + 1), quint16(300 + ch * 2), RegEntry::Input, false, nullptr, {}, RegEntry::F32});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 raw, В").arg(ch + 1), quint16(316 + ch * 2), RegEntry::Input, false, nullptr, {}, RegEntry::F32});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 статус").arg(ch + 1), quint16(332 + ch), RegEntry::Input, false, decodeAivStatus, {}});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 счётчик обновлений").arg(ch + 1), quint16(340 + ch), RegEntry::Input, false, nullptr, {}});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 средний код АЦП").arg(ch + 1), quint16(348 + ch), RegEntry::Input, false, nullptr, {}});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 состояние").arg(ch + 1), quint16(356 + ch), RegEntry::Input, false, decodeAivState, {}});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 мин. код").arg(ch + 1), quint16(364 + ch), RegEntry::Input, false, nullptr, {}});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 макс. код").arg(ch + 1), quint16(372 + ch), RegEntry::Input, false, nullptr, {}});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 шум, LSB RMS").arg(ch + 1), quint16(380 + ch * 2), RegEntry::Input, false, nullptr, {}, RegEntry::F32});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 выборок на 0xFFFF").arg(ch + 1), quint16(396 + ch), RegEntry::Input, false, nullptr, {}});
    for (int ch = 0; ch < 8; ++ch)
        e.push_back(T{QStringLiteral("Кан.%1 выборок на 0x0000").arg(ch + 1), quint16(404 + ch), RegEntry::Input, false, nullptr, {}});

    appendAnalogGlobals(e);
    e.push_back(T{QStringLiteral("Флаги модуля"),      127, RegEntry::Input, false, decodeAivModuleFlags, {}});
    e.push_back(T{QStringLiteral("Отсчётов на канал за окно"), 128, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Окон измерения (счётчик)"), 131, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Переполнений слота"), 132, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Ошибок регистров диапазона"), 133, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Попыток запуска АЦП"), 134, RegEntry::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Команда канала"), 131, RegEntry::Holding, true, nullptr,
                  QStringLiteral("0xA200+ch = %1+ch RESTART  |  0xA300 = %2 APPLY (ch 0..7)")
                      .arg(0xA200).arg(0xA300)});
    e.push_back(T{QStringLiteral("Окно измерения, мс"), 132, RegEntry::Holding, true, nullptr, QStringLiteral("100 (50+60 Гц, 320 выборок) / 20 (только 50 Гц)")});

    // Service: input-network model (133..150) and diagnostic thresholds (151..154).
    static const char *kModel[] = {
        "V_REF, В", "R_top, Ом", "R_shunt, Ом", "R_adc, Ом", "R_IN, Ом",
        "V_B ±10.24 В", "V_B ±5.12 В", "V_B 0..10.24 В", "V_B 0..5.12 В",
    };
    for (int i = 0; i < 9; ++i)
        e.push_back(T{QStringLiteral("Сервис: %1").arg(QString::fromUtf8(kModel[i])), quint16(133 + i * 2),
                      RegEntry::Holding, true, nullptr, QStringLiteral("float"), RegEntry::F32});
    static const char *kDiag[] = { "V2-10 обрыв, В", "V превышение, В" };
    for (int i = 0; i < 2; ++i)
        e.push_back(T{QStringLiteral("Диагностика: %1").arg(QString::fromUtf8(kDiag[i])), quint16(151 + i * 2),
                      RegEntry::Holding, true, nullptr, QStringLiteral("float"), RegEntry::F32});

    return e;
}

// 8AOV: status bits and register addresses mirror modbus_app.h (FW 1.0).
QString decodeAovChannel(quint16 v)
{
    static const char *names[] = {"OVERLOAD", "EXT_VOLTAGE", "SETPOINT_CLAMPED",
        "SUBSTITUTE_ACTIVE", "DISABLED", "NOT_VALID", "DIAG_BLANKED"};
    QStringList flags;
    for (int bit = 0; bit < 7; ++bit)
        if (v & (1u << bit)) flags << QString::fromLatin1(names[bit]);
    return flags.isEmpty() ? QStringLiteral("OK") : flags.join(QStringLiteral(", "));
}

QString decodeAovModule(quint16 v)
{
    static const char *names[] = {"ANA_POWER_FAIL", "DAC_COMM_FAIL", "DAC_FAIL",
        "DAC_REF_ALARM", "ADC_COMM_FAIL", "NOT_CALIBRATED", "CAL_CRC_ERROR",
        "COMM_TIMEOUT", "PARAM_CRC_ERROR", "SERVICE"};
    QStringList flags;
    for (int bit = 0; bit < 10; ++bit)
        if (v & (1u << bit)) flags << QString::fromLatin1(names[bit]);
    if (v & 0x8000) flags << QStringLiteral("ANY_ERROR");
    return flags.isEmpty() ? QStringLiteral("OK") : flags.join(QStringLiteral(", "));
}

QString decodeAovResult(quint16 v)
{
    static const char *names[] = {"OK", "Состояние", "Точки", "k_dac", "b_dac",
                                  "k_adc", "b_adc", "Flash", "Аргумент"};
    if (v == 0xffff) return QStringLiteral("Занято");
    return v < 9 ? QString::fromUtf8(names[v]) : QStringLiteral("?");
}

QVector<RegEntry> build8AOV()
{
    using T = RegEntry;
    QVector<T> e;
    auto channels = [&](quint16 base, const QString &name, const QString &hint = {},
                        QString (*decode)(quint16) = nullptr) {
        const bool writable = base < 24;
        for (int ch = 0; ch < 8; ++ch)
            e.push_back(T{QStringLiteral("Кан.%1 %2").arg(ch + 1).arg(name), quint16(base + ch),
                          writable ? T::Holding : T::Input, writable, decode, hint});
    };
    channels(0, QStringLiteral("уставка S7"), QStringLiteral("0..32511; 27648 = 10 В"));
    channels(8, QStringLiteral("уставка, мВ"), QStringLiteral("0..11759; та же уставка"));
    channels(16, QStringLiteral("замещение S7"), QStringLiteral("0..32511"));
    appendAnalogGlobals(e);
    auto hr = [&](quint16 addr, const char *name, const char *hint, T::Fmt fmt = T::U16) {
        e.push_back(T{QString::fromUtf8(name), addr, T::Holding, true, nullptr, QString::fromUtf8(hint), fmt});
    };
    hr(140, "Маска включения каналов", "0..0xFF");
    hr(141, "Маска диагностики", "0..0xFF");
    hr(142, "Порог диагностики, мВ", "50..5000; без калибровки минимум 500");
    hr(143, "Задержка диагностики, мс", "5..5000");
    hr(144, "Пауза после изменения, мс", "0..2000");
    hr(145, "Перегрузка", "0=удержание, 1=0 В и повтор");
    hr(146, "Период повтора, с", "1..600");
    hr(147, "Таймаут связи, мс", "0=выкл, 100..60000");
    hr(148, "Потеря связи", "0=удержание, 1=замещение");
    hr(149, "Запуск", "0=0 В, 1=замещение");
    hr(150, "Диапазон", "0=0..10 В");
    hr(151, "Сброс параметров без сети", "0x5A5A; без сохранения");
    hr(200, "Сервисный режим", "0xCA1B=вход, 0=выход; диагностика и таймаут отключены");
    hr(201, "Сервис: канал", "0..7");
    hr(202, "Сервис: код ЦАП", "0..65535");
    e.push_back(T{QStringLiteral("Сумма 64 отсчётов АЦП"), 203, T::Holding, false, nullptr, {}, T::U32});
    hr(205, "Измеренное напряжение, мкВ", "int32", T::I32);
    e.push_back(T{QStringLiteral("Результат команды"), 208, T::Holding, false, decodeAovResult, {}});
    hr(209, "Сервис: серийный номер", "uint32", T::U32);
    hr(211, "Сервис: дата калибровки", "Unix, uint32", T::U32);
    // The online tab writes in row order: submit service data before the command.
    hr(207, "Сервисная команда", "1/2=точка, 3=расчёт, 4=запись Flash, 5=отмена, 6=перезапуск DC/DC");
    channels(300, QStringLiteral("обратная связь, мВ"), {},
             [](quint16 v) { return QStringLiteral("%1 мВ").arg(qint16(v)); });
    channels(308, QStringLiteral("применённое значение S7"));
    channels(316, QStringLiteral("статус"), {}, decodeAovChannel);
    e.push_back(T{QStringLiteral("Статус модуля"), 324, T::Input, false, decodeAovModule, {}});
    e.push_back(T{QStringLiteral("Ошибки SPI ЦАП"), 325, T::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Ошибки АЦП"), 326, T::Input, false, nullptr, {}});
    e.push_back(T{QStringLiteral("Дата калибровки, Unix"), 327, T::Input, false, nullptr, {}, T::U32});
    channels(329, QStringLiteral("код ЦАП"));
    channels(337, QStringLiteral("код АЦП"));
    e.push_back(T{QStringLiteral("Серийный номер"), 345, T::Input, false, nullptr, {}, T::U32});
    e.push_back(T{QStringLiteral("Перезапуски DC/DC"), 347, T::Input, false, nullptr, {}});
    return e;
}

} // namespace

// ---- Public API ------------------------------------------------------------
QVector<QString> mapNames()
{
    return {
        QStringLiteral("12DI"),
        QStringLiteral("12DO"),
        QStringLiteral("4RTD"),
        QStringLiteral("8AIC"),
        QStringLiteral("8AOC"),
        QStringLiteral("8UAI"),
        QStringLiteral("8AIV"),
        QStringLiteral("8AOV"),
    };
}

MapId mapIdForIndex(int index)
{
    switch (index) {
    case 0:  return MapId::M12DI;
    case 1:  return MapId::M12DO;
    case 2:  return MapId::M4RTD;
    case 3:  return MapId::M8AIC;
    case 4:  return MapId::M8AOC;
    case 5:  return MapId::M8UAI;
    case 6:  return MapId::M8AIV;
    case 7:  return MapId::M8AOV;
    default: return MapId::M12DI;
    }
}

namespace {

// The write field parses decimal by default and hex only with a "0x" prefix,
// so every magic hint carries both spellings.
QString magicHint(std::initializer_list<std::pair<quint16, const char *>> items)
{
    QStringList parts;
    for (const auto &it : items)
        parts << QStringLiteral("0x%1 = %2 %3")
                     .arg(QString::number(it.first, 16).toUpper().rightJustified(4, QChar('0')))
                     .arg(it.first)
                     .arg(QString::fromUtf8(it.second));
    return parts.join(QStringLiteral("  |  "));
}

// Family-wide trigger registers (HR117/118/119/132) get one-click buttons and
// a dec+hex hint. Module-specific extras (8AOC analog power-cycle) are added
// by the caller. Calibration COMMIT (HR131) deliberately gets no button: it
// needs a slot number and is irreversible.
void attachStandardActions(QVector<RegEntry> &e, bool analogPowerCycle, bool calEraseArm)
{
    for (RegEntry &r : e) {
        if (r.type != RegEntry::Holding || !r.writable) continue;
        switch (r.addr) {
        case 117:
            r.actions = { {QStringLiteral("SAVE"), 0xA5A5} };
            r.writeHint = magicHint({{0xA5A5, "сохранить настройки"}});
            break;
        case 118:
            r.actions = { {QStringLiteral("REBOOT"), 0xB00B},
                          {QStringLiteral("BOOT"), 0xB007},
                          {QStringLiteral("KSZ RST"), 0x8863} };
            if (analogPowerCycle) {
                r.actions.push_back({QStringLiteral("PWR CYCLE"), 0xA0FF});
                r.writeHint = magicHint({{0xB00B, "reboot"}, {0xB007, "bootloader"},
                                         {0x8863, "KSZ8863 reset"}, {0xA0FF, "analog power-cycle"}});
            } else {
                r.writeHint = magicHint({{0xB00B, "reboot"}, {0xB007, "bootloader"},
                                         {0x8863, "KSZ8863 reset"}});
            }
            break;
        case 119:
            r.actions = { {QStringLiteral("FACTORY"), 0xDEAD, true} };
            r.writeHint = magicHint({{0xDEAD, "сброс к заводским"}});
            break;
        case 132:
            if (!calEraseArm) break;
            r.actions = { {QStringLiteral("ARM ERASE"), 0xC1A5, true} };
            r.writeHint = magicHint({{0xC1A5, "взвести стирание калибровки (затем кнопка на модуле)"}});
            break;
        default:
            break;
        }
    }
}

// Enumerated holding registers get a drop-down instead of a free text field.
// Keyed by decoder, so every map using e.g. decodeLedMode gets the same list
// and the labels always match the "Расшифровка" column. Registers that take a
// number (filters, thresholds, IP octets, masks, triggers) have no entry here.
void attachChoices(QVector<RegEntry> &e)
{
    struct Enum { QString (*decode)(quint16); quint16 max; };
    static const Enum kEnums[] = {
        {decodeLedMode, 2},     {decodeNetMode, 2},     {decodeBool01, 1},
        {decodeDqState, 1},     {decodeDqLossMode, 2},  {decodeRtdType, 20},
        {decodeAlphaMode, 1},   {decodeCalRange, 5},    {decodeSmoothing, 3},
        {decodeAicRate, 2},     {decodeAocLossMode, 2},
        {decodeUaiMode, 9},     {decodeNtcModel, 1},    {decodeAivMode, 5},
    };
    for (RegEntry &r : e) {
        if (r.type != RegEntry::Holding || !r.writable || r.fmt != RegEntry::U16 || !r.decode)
            continue;
        for (const Enum &en : kEnums) {
            if (en.decode != r.decode) continue;
            for (quint16 v = 0; v <= en.max; ++v)
                r.choices.push_back({v, QStringLiteral("%1 — %2").arg(v).arg(en.decode(v))});
            break;
        }
    }
}

} // namespace

QVector<RegEntry> entriesFor(MapId id)
{
    QVector<RegEntry> e;
    switch (id) {
    case MapId::M12DI: e = build12DI(); break;
    case MapId::M12DO: e = build12DO(); break;
    case MapId::M4RTD: e = build4RTD(); break;
    case MapId::M8AIC: e = build8AIC(); break;
    case MapId::M8AOC: e = build8AOC(); break;
    case MapId::M8UAI: e = build8UAI(); break;
    case MapId::M8AIV: e = build8AIV(); break;
    case MapId::M8AOV: e = build8AOV(); break;
    case MapId::Free:  return {};
    }
    attachStandardActions(e, id == MapId::M8AOC, id != MapId::M8AIV);
    attachChoices(e);
    return e;
}

bool isStub(MapId)
{
    return false; // all known module maps are now implemented
}

} // namespace maps
