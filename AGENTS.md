# AGENTS.md

Desktop client for the PLCJS ETH I/O module family — Qt6 Widgets, C++17,
Windows. Discovers modules, browses their Modbus register maps and flashes
firmware over Modbus TCP. This file is the orientation map for agents;
user-facing documentation lives in `README.md`.

This is the only x86 project in the workspace; everything else is STM32F407
firmware. It contains **hand-written re-implementations** of protocols defined in
the firmware repos — there is no shared code, so it drifts silently. See
*Multi-repo*.

`README.md` is user-facing. Development workflow, build details and internal
source layout live here.

## Build

Qt6 (Widgets, Network), CMake >= 3.19, C++17. No CMake presets; no external
dependencies beyond Qt (the Modbus client is hand-rolled on `QTcpSocket`).

Developer build (Qt in `C:\Qt`, MinGW):

```powershell
$env:Path = "C:\Qt\Tools\mingw1310_64\bin;" + $env:Path
& "C:\Qt\Tools\CMake_64\bin\cmake.exe" -B build -G Ninja `
    "-DCMAKE_MAKE_PROGRAM=C:/Qt/Tools/Ninja/ninja.exe" `
    "-DCMAKE_PREFIX_PATH=C:/Qt/6.11.1/mingw_64" `
    "-DCMAKE_C_COMPILER=C:/Qt/Tools/mingw1310_64/bin/gcc.exe" `
    "-DCMAKE_CXX_COMPILER=C:/Qt/Tools/mingw1310_64/bin/g++.exe"
& "C:\Qt\Tools\CMake_64\bin\cmake.exe" --build build
```

Or open `CMakeLists.txt` in Qt Creator (kit Desktop Qt 6.11.1 MinGW 64-bit).

Release build is a single self-contained `.exe` linked against a size-optimised
**static** Qt at `D:/qt-static/install-size`, built with
`-DCMAKE_BUILD_TYPE=MinSizeRel`.

Static Qt (`qtbase 6.11.1`) is configured as:

```powershell
configure -static -static-runtime -release -platform win32-g++ `
    -no-opengl -no-openssl -optimize-size -no-feature-gif -no-feature-jpeg `
    -nomake examples -nomake tests -prefix D:/qt-static/install-size `
    -- "-DCMAKE_CXX_FLAGS=-ffunction-sections -fdata-sections" `
       "-DCMAKE_C_FLAGS=-ffunction-sections -fdata-sections"
```

Static app build:

```powershell
$env:Path = "C:\Qt\Tools\mingw1310_64\bin;C:\Qt\Tools\Ninja;C:\Qt\Tools\upx;" + $env:Path
& "C:\Qt\Tools\CMake_64\bin\cmake.exe" -B build-static -G Ninja `
    "-DCMAKE_BUILD_TYPE=MinSizeRel" `
    "-DCMAKE_PREFIX_PATH=D:/qt-static/install-size" `
    "-DCMAKE_C_COMPILER=C:/Qt/Tools/mingw1310_64/bin/gcc.exe" `
    "-DCMAKE_CXX_COMPILER=C:/Qt/Tools/mingw1310_64/bin/g++.exe"
& "C:\Qt\Tools\CMake_64\bin\cmake.exe" --build build-static
```

Two build-system landmines, both already solved; do not "simplify" them:
- **RC compiler.** On Windows the build prefers `llvm-windres` (auto-detected in
  `C:/Qt/Tools/llvm-mingw1706_64/bin`). GNU `windres` silently emits a malformed
  VERSIONINFO block that Explorer cannot read.
- **No LTO.** `-ltcg` / `-flto` is deliberately not used: the bundled MinGW GCC
  13.1.0 dies with an internal compiler error. Size is reclaimed via
  `-optimize-size`, `-ffunction-sections` and `--gc-sections` instead.

`qt_add_executable` (not plain `add_executable`) is required so a static Qt
auto-imports its platform/style plugins.

`tests/protocol_tests.cpp` checks the MAC register mapping, legacy status reads,
identity rejection, multi-device/IP-conflict selection and image headers.
It is built when `BUILD_TESTING=ON`; run
`ctest --test-dir build-static --output-on-failure` for the static build.
These host tests do not replace a real-module OTA/reconnect/power-cut campaign.

### Release artefact lives in the repo

The static build output is **committed**:
`build-static/module_tool_<MAJOR>.<MINOR>.<PATCH>.exe` (e.g.
`module_tool_1.3.14.exe`). `.gitignore` ignores everything else under `build-*/`
(CMake cache, ninja files, autogen) and un-ignores only `build-static/*.exe`.
The file name is derived by CMake from the `APP_VERSION_*` defines in
`src/app_version.h` (`OUTPUT_NAME`, static build only); do not rename the exe by
hand. Rebuild and commit the exe together with any source change so the tracked
binary always matches the tracked sources.

**On a new machine the static toolchain must be recreated first** — the static
Qt at `D:/qt-static/install-size` is a local artefact, not part of the repo or
of the Qt installer. Download `qtbase-everywhere-src-6.11.1`, run the configure
line above in an out-of-source dir (e.g. `D:/qt-static/build-size`), then
`cmake --build . --parallel && cmake --install .`. Only qtbase is needed. If the
paths differ, adjust `CMAKE_PREFIX_PATH` in the `build-static` configure line
(and the `HINTS` for `llvm-windres` / `upx` in `CMakeLists.txt` if those moved).
UPX is optional: without it the exe is ~20 MB instead of ~6 MB but otherwise
identical.

## Source map (`src/`)

| Path | Responsibility |
|---|---|
| `main.cpp`, `MainWindow.*` | Entry point; a `QTabWidget` with three tabs. |
| `tabs/DiscoveryTab.*` | PDP discovery UI: list by MAC, assign network, set name, flash LED, reboot, factory reset. |
| `tabs/OnlineTab.*` | Register browser. "Карта модуля" selector switches between named per-module maps. |
| `tabs/FwUpdateTab.*` | Firmware-update UI (pick `.bin`, addresses, progress, log). |
| `tabs/FwWorker.*` | The OTA state machine, run off the GUI thread. |
| `maps/ModuleMaps.*` | Named register maps — `build12DI()`, `build12DO()`, `build4RTD()`, `build8AIC()`, `build8AOC()`, `build8UAI()`, `build8AIV()`, `build8AOV()`. |
| `protocol/Pdp.*` | PLCJS Discovery Protocol client (UDP/20556 broadcast). |
| `protocol/BootloaderProtocol.*` | Bootloader OTA register interface. |
| `modbus/ModbusTcpClient.*` | Minimal Modbus TCP client over `QTcpSocket`. |
| `modbus/Crc32.*` | CRC32 for OTA image metadata. |
| `app_version.h`, `version.h` | Version single source of truth (see below). |
| `app.rc`, `resources.qrc` | Windows VERSIONINFO / exe icon; embedded window icon. |

## Invariants

### Version policy — bump the patch on every change

**Mandatory.** Every change to the tool ships with a version bump. Because this
is a hand-distributed `.exe`, the version in the title bar and in the file
properties is the only way to know what a user is running.

`src/app_version.h` is the single source of truth — it is included by C++ **and**
by the Windows resource compiler, so it must contain no Qt types.

Bump checklist — **five** values in that one file, and they must agree:
1. `APP_VERSION_PATCH` (increment by one; or `APP_VERSION_MINOR` for a feature
   release, resetting patch to 0).
2. `APP_VERSION_STR` — e.g. `"1.0.6.0"`.
3. `APP_PRODUCT_VER` — e.g. `"1.00.06"`.
4. `APP_VERSION_MAJOR` / `APP_VERSION_MINOR` / `APP_VERSION_BUILD` as applicable.

The strings are duplicated deliberately and must stay in sync with the numeric
defines. Changing the numbers without the strings produces an `.exe` whose file
properties disagree with its title bar.

Every bump changes the committed release exe name; replace the old exe in the
same commit so exactly one release binary stays tracked.

Changelog: every version bump also adds an entry (`DATE -- reason`, appended at the end)
to the shared `CHANGELOG.md` / `CHANGELOG.txt` in the bootloader repo
(`BOOTLOADER_PLCJS_ETH_MODULE_STM32F407VGT6`) - one file for all repos.

### Protocol fidelity
`Pdp.cpp` and `BootloaderProtocol.cpp` are ports, not shared code. They must
match the firmware byte-for-byte:

- **PDP:** UDP/20556 broadcast both ways, protocol version 1, 16-byte header,
  response flag `0x80`, fixed **38-byte** IDENTIFY payload with a fixed 16-byte
  name field (15 chars + NUL). Requests are honoured when the target MAC is
  all-zero or the device's own.
- **OTA:** `BEGIN_UPDATE`(1) → write-block → `FINALIZE_UPDATE`(2) →
  `INSTALL_UPDATE`(3) → `REBOOT`(5), with `ABORT_UPDATE`(4). Bootloader magic
  `0xB00710AD`. Block payload capped at 240 bytes (120 registers).

Since tool 1.3.15 / BL 1.8:
- IR `0x0019..0x001B` contains MAC bytes, high byte first; legacy status remains
  25 registers, verified identity reads 28. No existing offsets move.
- Modifying BL actions always select through PDP and verify MAC on the same
  TCP connection used for writes, also after reconnect/SET_NET. Multiple BLs
  require a MAC; observed IP conflicts fail. Never restore the magic-only
  fast path. Legacy BLs remain readable but protected writes fail closed.
- Learn the application's MAC before requesting BL entry and retain it across
  the reset; do not rediscover an arbitrary sole BL after losing that identity.
- FINALIZE waits for explicit INSTALL, including after reset. The BL locks
  writes during installation (Modbus exception 6); disconnect does not cancel it.
- Installation success requires BL OK or the selected MAC's application with
  the expected product/version. Connection loss alone is inconclusive.
- One active BL TCP client, 30 s idle timeout, 5 s partial ADU timeout. Request
  timeouts during update allow 15 s for Flash operations.
- PDP wire layout stays unchanged; BL SET_NET/REBOOT now require an exact
  nonzero target MAC and are rejected while installing. Broadcast IDENTIFY stays.

Broadcast replies mean **inbound UDP 20556 must be allowed in the Windows
firewall**, or discovery silently returns nothing. This is the single most common
"the tool is broken" report; the rule is in `README.md`.

### VPN / TUN hardening (host side, not firmware)
The second most common report is a VPN client (Xray, sing-box, Clash) in TUN
mode hijacking the default route — packets to the module go into the tunnel
and never reach the wire; the firmware sees nothing and cannot help. The tool
defends itself (since 1.3.13), keep these in place:

- `main.cpp` sets `QNetworkProxy::setApplicationProxy(NoProxy)` for every socket.
- `ModbusTcpClient::connectToServer` binds the socket to the local adapter on
  the target's subnet (`pdp::nicForPeer`) before `connectToHost`; Windows'
  strong-host model then forces egress via that adapter. Off-subnet targets
  are left to normal routing.
- All PDP sends go through `pdp::sendBroadcast`, which emits the NIC's
  subnet-directed broadcast (on-link route) *and* `255.255.255.255`.
- `DiscoveryTab::refreshNics` lists physical adapters first and tags
  TUN/hypervisor ones `[виртуальный]` (`pdp::isVirtualInterface`: interface
  type + name heuristics). Extend the hint list there, not at call sites.

What code cannot fix: WFP-level interception (`strict_route`/`auto_route`).
That needs a `geoip:private → direct` rule in the VPN client.

### Register maps
`float32` values occupy two registers, **high word first** (`register[N]` = bits
31..16). This matters for the 4RTD map; a wrong word order yields
plausible-looking garbage rather than an error.

Module IDs decoded in `ModuleMaps.cpp` (IR125): `0x12D1` 12DI, `0x12D0` 12DO,
`0x04D1` 4RTD, `0x08AC` 8AIC, `0x08A0` 8AOC, `0x08A7` 8UAI, `0x08A5` 8AIV, `0x08A8` 8AOV, `0x04DD` 4RD. These must match `MODULE_ID_*` in each firmware's
`modbus_app.h`.

When a firmware's register map changes, the corresponding `buildXXX()` must be
updated here or the tool shows stale rows. Nothing detects this automatically.

The family-wide trigger registers (HR117 save, HR118 reboot/boot/KSZ reset,
HR119 factory reset, HR132 cal-erase arm) get one-click buttons and a
`0xHEX = dec` hint from `attachStandardActions()` in `ModuleMaps.cpp` — a
post-pass over every map keyed by address, so a new map gets them for free.
The write field parses **decimal by default, hex only with a `0x` prefix**;
that is why every magic hint spells out the decimal value. HR131 (calibration
COMMIT) deliberately has no button: it needs a slot number and is irreversible.

Save confirmation: after the SAVE trigger `OnlineTab::verifySave()` waits for the
link to return (the module blocks on the Flash write and may re-apply the
network), reads the written registers back and compares them, and — when the
firmware has it — reads the save counter IR129 / last result IR130 (added in
12DI 1.11, 12DO 1.11, 4RTD 2.11, 8AIC 1.6, 8AOC 1.4; the counter advances only
after the Flash write and its read-back succeeded). Older firmware answers the
IR129 read with an exception and the tool falls back to the register read-back.
Write/save results go to the 5 s `m_notice` label next to the poll controls, not
to the status line that every poll cycle overwrites.

PDP `SET_NET`: `pdp::setNetStatic()` returns the device's status (0 applied, 1
refused, -1 no answer). Firmware (bootloader 1.9, apps above) probes the address
with ARP before applying it and answers after ~1 s, so callers must wait; status 1
means the address is in use (PC, PLC or another module) or the device is busy.
`DiscoveryTab::onApplyNet()` also rejects an address already shown in the
discovery table, and `FwWorker` refuses one owned by another PDP device.

Enumerated holding registers (sensor type, LED mode, net mode, smoothing, gain
override, alpha mode, enable/DQ 0-1, comms-loss mode, ADC rate) get a
drop-down instead of a text field. `attachChoices()` in `ModuleMaps.cpp` builds
the list **from the row's decoder** (table `kEnums`: decoder + max code), so the
labels always match the "Расшифровка" column. A new enum register needs only a
decoder plus a `kEnums` line; numeric registers (filters, thresholds, octets,
masks, triggers) must not be added there. The first combo item "— не менять —"
means "skip on Записать"; `OnlineTab::writeText()` is the single reader for
both widget kinds.

## Known stale documentation

The header comment in `src/maps/ModuleMaps.h` still says 12DO is a stub and
that Free/stub maps return empty. That is outdated: 12DO and 4RTD are fully
implemented, the visible UI no longer exposes the free map, and `entriesFor()`
returns real rows for every visible map.

## Multi-repo workspace

Sibling firmware repos under `E:\STM_Programming\`:

| Repo | product_id | IR125 | Mirrored here by |
|---|---|---|---|
| `PLCJS_ETH_MODULE_12DI_D4MG_...` | `0x504C1201` | `0x12D1` | `build12DI()` |
| `PLCJS_ETH_MODULE_12DQ_D4MG_...` | `0x504C1202` | `0x12D0` | `build12DO()` |
| `PLCJS_ETH_MODULE_4RTD_D4MG_...` | `0x504C0403` | `0x04D1` | `build4RTD()` |
| `PLCJS_ETH_MODULE_8AIC_D4MG_...` | `0x504C0804` | `0x08AC` | `build8AIC()` |
| `PLCJS_ETH_MODULE_8AOC_D4MG_...` | `0x504C0806` | `0x08A0` | `build8AOC()` |
| `PLCJS_ETH_MODULE_8UAI_D4MG_...` | `0x504C0807` | `0x08A7` | `build8UAI()` — RTD/KTY table bodies (1000 + ch*128) deliberately not listed: the Online tab reads row by row. |
| `PLCJS_ETH_MODULE_8AOV_D4MG_...` | `0x504C0808` | `0x08A8` | `build8AOV()` (1.3.20). High word first: I32 HR205, U32 HR203/209/211 and IR327/345. HR207 follows service data; HR117 does not save calibration. |
| `PLCJS_ETH_MODULE_8AIV_D4MG_...` | `0x504C0805` | `0x08A5` | `build8AIV()` — compact map (HR 0..87 and 101..154, IR 300..411). HR132 is the integration window here, so `attachStandardActions()` must not attach the 4RTD/8AIC "ARM ERASE" button to it (`calEraseArm` is false for 8AIV). |
| `BOOTLOADER_PLCJS_ETH_MODULE_STM32F407VGT6` | — | — | `BootloaderProtocol.*`, `FwWorker.*` |

The authoritative definitions live in the firmware repos:
- Register maps — the header comment of each firmware's
  `Application/modbus/modbus_app.h`.
- PDP wire format — each firmware's `Application/discovery/discovery.c`.
- OTA protocol — the bootloader's `Application/modbus/fw_update_proto.h`; the
  reference client implementation is its `tools/fw_update.mjs`, which `FwWorker`
  was ported from.
- Flash layout and `fw_header_t` — the bootloader's `Application/flash/flash_map.h`
  and `Application/validate/app_validate.h`.

When a protocol changes, the same change must be made in **three** independent
implementations: the firmware C code, `tools/fw_update.mjs` in the bootloader
repo, and this Qt code. Consult the firmware source rather than guessing from
this repo's ports.

The three firmware variants are now aligned on shared subsystems, and all of them
support HR118 `0x8863` (KSZ8863 switch reset). Their register maps still differ
substantially by function, so do not assume a register exists on every module
just because one map has it.

## Maintaining this file

`AGENTS.md` is a living document, not a one-time write. Update it **in the same
commit** as the change it describes — a stale map is worse than no map, because
it actively misleads. Touch it when:

- a protocol port (`Pdp.cpp`, `BootloaderProtocol.cpp`) changes to match a
  firmware-side wire-format change;
- a register map is added or changed in `ModuleMaps.cpp` (mirror of a firmware
  `modbus_app.h` change);
- the build procedure, static-Qt line, tracked release artefact policy or other
  development workflow changes;
- `APP_VERSION_PATCH` / `APP_VERSION_MINOR` is bumped and the version-policy
  text needs the new example value;
- a module ID is added or a new `buildXXX()` is introduced;
- a cross-repo contract changes (PDP wire format, OTA protocol, `fw_header_t`,
  flash map) — update the *Multi-repo* section here **and** the corresponding
  section in the sibling repo(s).

Pure refactors with no behavioural change do not require an update, but when in
doubt, update — the cost is a few lines of text, the cost of a stale invariant
is a field bug.
