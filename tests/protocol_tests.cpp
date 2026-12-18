#include "maps/ModuleMaps.h"
#include "protocol/BootloaderProtocol.h"
#include "protocol/Pdp.h"
#include <QSet>
#include <cassert>

static void testVoltageOutputs()
{
    using namespace maps;
    const int index = mapNames().indexOf(QStringLiteral("8AOV"));
    assert(index >= 0 && mapIdForIndex(index) == MapId::M8AOV);
    QSet<int> holding, input;
    for (const auto &r : entriesFor(MapId::M8AOV)) {
        auto &seen = r.type == RegEntry::Holding ? holding : input;
        for (int i = 0; i < (r.fmt == RegEntry::U16 ? 1 : 2); ++i) {
            assert(!seen.contains(r.addr + i));
            seen.insert(r.addr + i);
        }
        if (r.type == RegEntry::Input) {
            assert(!r.writable);
            if (r.addr == 125) assert(r.decode(0x08a8) == QStringLiteral("8AOV"));
            if (r.addr == 300) assert(r.decode(0xffff).startsWith(QStringLiteral("-1")));
            if (r.addr == 324) assert(r.decode(0x8200).contains(QStringLiteral("SERVICE")));
            if (r.addr == 327 || r.addr == 345) assert(r.fmt == RegEntry::U32);
        } else {
            assert(r.writable == (r.addr != 130 && r.addr != 203 && r.addr != 208));
            if (r.addr == 205) assert(r.fmt == RegEntry::I32);
            if (r.addr == 203 || r.addr == 209 || r.addr == 211) assert(r.fmt == RegEntry::U32);
            if (r.addr == 118) assert(r.actions.size() == 3); // No 8AOC power-cycle trigger.
            if (r.addr >= 200) assert(r.actions.isEmpty());
        }
    }
    for (int a = 0; a <= 347; ++a) {
        assert(holding.contains(a) == (a <= 23 || (a >= 101 && a <= 119) || a == 130 ||
                                       (a >= 140 && a <= 151) || (a >= 200 && a <= 212)));
        assert(input.contains(a) == ((a >= 120 && a <= 123) || a == 125 || a == 126 ||
                                     a == 129 || a == 130 || a >= 300));
    }
}

int main()
{
    testVoltageOutputs();
    const QString mac = QStringLiteral("02:00:12:34:56:78");
    QVector<quint16> regs(boot::IR_COUNT_WITH_MAC, 0);
    regs[0] = 0xb007; regs[1] = 0x10ad; regs[3] = 0x0108;
    regs[25] = 0x0200; regs[26] = 0x1234; regs[27] = 0x5678;
    auto status = boot::parseStatus(regs);
    assert(status.mac == mac);
    assert(boot::identityError(status, mac).isEmpty());
    assert(!boot::identityError(status, QStringLiteral("02:00:12:34:56:79")).isEmpty());
    assert(boot::normalizeMac(QStringLiteral("02-00-12-34-56-78")) == mac);
    assert(boot::normalizeMac(QStringLiteral("ff:ff:ff:ff:ff:ff")).isEmpty());
    assert(boot::normalizeMac(QStringLiteral("00:00:00:00:00:00")).isEmpty());
    regs.resize(boot::IR_COUNT);
    regs[3] = 0x0107;
    status = boot::parseStatus(regs);
    assert(status.magic == boot::kBootloaderMagic && status.mac.isEmpty());
    assert(!boot::identityError(status, mac).isEmpty());

    pdp::Device a, b, selected;
    a.macStr = mac; a.ip = QStringLiteral("169.254.86.120"); a.inBoot = true;
    b.macStr = QStringLiteral("02:00:12:34:56:79");
    b.ip = QStringLiteral("169.254.86.121"); b.inBoot = true;
    QString error;
    assert(pdp::selectBootloader({a}, {}, selected, &error) && selected.macStr == mac);
    assert(!pdp::selectBootloader({a, b}, {}, selected, &error) && !error.isEmpty());
    assert(pdp::selectBootloader({a, b}, mac, selected, &error) && selected.macStr == mac);
    assert(!pdp::selectBootloader({b}, mac, selected, &error));
    b.ip = a.ip;
    assert(!pdp::selectBootloader({a, b}, mac, selected, &error) && !error.isEmpty());

    QByteArray image(boot::kFwHeaderOffset + 28, '\0');
    image.replace(boot::kFwHeaderOffset, 4, QByteArray::fromHex("4a434c50"));
    assert(boot::parseFwHeader(image).valid);
    image[boot::kFwHeaderOffset + 16] = 1;
    assert(!boot::parseFwHeader(image).valid);
    assert(!boot::parseFwHeader(image.left(boot::kFwHeaderOffset + 16)).valid);
    return 0;
}
