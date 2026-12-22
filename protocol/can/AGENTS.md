# CAN — правила протокола

Наследовать корневой AGENTS.md. Прочитать README.md, docs/ARCHITECTURE.md,
docs/OTA_ARCHITECTURE.md и docs/OPEN_QUESTIONS.md.

- CAN не safety-rated канал и не замена аппаратному E-stop/блокировкам.
- Текущий 4-байтный heartbeat v1 и 500 мс — инертный host/bench envelope;
  это не согласованная версия production protocol и не разрешение движения.
- Реальные GPIO, arbitration ID, bitrate, termination, transceiver и USB/CAN
  mux определяются для конкретного стенда. Параметры подключённой пары и
  зарезервированный диагностический ID описаны в [CAN heartbeat](../../docs/CAN_HEARTBEAT_BENCH.md).
  Этот ID не относится к будущим командам движения или CAN OTA.
- Будущий протокол описывает capabilities/version negotiation, heartbeat,
  boot/session identity, machine state, coordinate frame/units, RPM/feed,
  fault codes, intent/ACK/reject, sequence, bounded timeouts и FW transport.
- Приём валидирует длины, диапазоны, версии, reserved поля и порядок.
  Повторный пакет не исполняет действие дважды; пропуски/stale/duplicates/
  wraparound/disconnect/reboot проверяются host/fault-injection тестами.
- ACK доставки не равен готовности/разрешению движения. Reconnect не ARM/START.
- Update-сеанс отделён от motion; chunks имеют sequence/offset/length/integrity,
  ограниченные ACK/retry/reassembly и полный SHA/подпись на стороне загрузчика.
  При reboot/потере сеанса требуется новое согласование безопасного состояния.
- Никаких CAN ожиданий в UI callbacks и никакого STEP из CAN ISR.
  До появления трансиверов проверять всё с memory/mock transport.
- PR-01 описывает требования, но не выделяет IDs и не меняет wire format.

## PR-07a: программная граница

Читать docs/STM32_UPDATE_TRANSPORT.md. update_session — logical structs, не
CAN frames или утверждённая production version. Fixed block ceiling256 не
задаёт Classic CAN fragmentation. Локальный begin/consumer ACK и opaque hash
не заменяют независимые signature/SHA/compatibility/quiescent/recovery gates.
У COMPLETE_UNVERIFIED нет install/commit/jump. Новых runtime callers, writer,
пинов/IDs/bitrate или physical inhibit в этом этапе нет. Unique boot/transfer
negotiation в PR-07a внешнее; PR-07f добавляет logical pool/handshake ниже.
Boot epoch uniqueness после reset остаётся внешним обязательством; identity не переиспользовать.
После reset требуется новый сеанс; volatile mock не доказывает durable recovery.
Host tests используют только RAM/OpenSSL oracle; embedded crypto dependency
не добавлять под видом CRC или вызова ESP32 verifier из F407 bootloader.

## PR-07e — terminal outcome channel

Читать docs/STM32_UPDATE_OUTCOME.md. Outcome/ACK — bounded historical peer
reports, НЕ authentication/install/local verified/physical ready proof. Не
назначать wire/CAN IDs/bitrate/codec. Bind image и raw metadata SHA; borrowed
completed DATA TX до terminal state, exact duplicate без redelivery/deadline
extension, mismatch/conflict/clock/retry/reset fail closed. Ни одно сообщение
не запускает/возобновляет motion. DATA deadlines не менять. После operator wait
нужны fresh negotiation и независимые полные checks до любого будущего install.

## PR-07f — volatile negotiation model

Читать docs/STM32_UPDATE_NEGOTIATION.md. Только logical typed C REQUEST/OFFER/
ACCEPT/CONFIRM, fixed boot pair/compatibility tag/generation и monotonic pool
counters. No wire IDs/codec/version/bitrate, runtime caller или identity provider.
Single-use take не является auth/install token; copied descriptor не оживляет
сеанс. Не clear/reinit live state или reset counters ради retries. Boot epochs/
persistence/collision policy/authentication ещё не реализованы. Полностью matching
forged reply может пройти; не объявлять защитой от attacker или physical safe state.
DATA lifetime и independent crypto/model/lease gates сохраняются.

## PR-07j — opt-in byte codec draft

Читать docs/STM32_UPDATE_WIRE.md. Отдельная tv4_update_wire library, не runtime
CAN driver или production wire version. Existing typed APIs/core policies прежние;
shared tv4_neg_message_valid проверяет только shape. Explicit header/tokens/LE,
exact bounded message, no C layout/padding/tail, decode failure zero output.
Input/output spans valid/disjoint/exclusive, no in-place/ISR/threads. CRC не
вычислять повторно в codec: unchanged DATA RX проверяет его до progress/consume.
Opaque tags/hashes/outcomes/codec OK не authentication/install/physical state.
Malformed traffic не отменяет обязанность owner poll clocks; deadlines прежние.
Future fragmentation/reassembly/metadata-signature transfer/identity/authentication
и production adoption ещё открыты. Не назначать IDs/bitrate/pins/driver или
подключать в MCU app/CAN/HMI. Byte fixtures не настоящие CAN frames/boot epochs.
Host/ARM budgets и negative cases обязательны; только text evidence, no binaries.

## PR-07k — opt-in bounded fragments

Читать docs/STM32_UPDATE_FRAGMENTS.md. Только local envelope v1/route/generation,
no serialized identity/authentication/reboot anti-replay claim. Fixed286byte
buffers, no live reinit/copy/move/counter reset; explicit config/deadlines/quota.
Peek не progress, commit только exact locally queued frame, не remote ACK.
RX no silent restart; duplicates/rejects/BUSY не продлевают deadlines; READY
unchecked/one codec take не dispatch/CRC/crypto/install/physical authority.
Poll clocks без traffic, sticky context/clock/exhaustion нельзя clear. Все
existing logical/independent verifier/lease/model/deadline gates прежние. Не
подключать в app/ISR/driver, не выбирать production CAN IDs/bitrate/pins или
Flash map. Host/ARM/archive/import/frame/negative guards и text evidence обязательны.

## PR-07l — host scheduling fixture

Читать docs/STM32_UPDATE_TIMING.md. tests/fragment_test_link только HOST: bounded
single frame slot per direction/explicit delays/shared caller clock, без sleep,
heap или driver. Не переносить target в ARM/runtime. Upper APIs/limits/deadlines
не менять, recovery не reinit/reset counters/time. New local generation не
wire authentication/reboot replay isolation; негативный test сохраняет этот
known blocker. CPU/bitrate/physical scheduling не измерены; synthetic timings
не defaults. Source hashes/text evidence/host+sanitizers/scope gates обязательны.

## PR-07m — metadata container/receiver

Читать docs/STM32_METADATA_TRANSPORT.md. Отдельная opt-in library, no runtime.
Distinct globally fresh metadata DATA ID и local image binding, no same-ID role
mixing. High-water проверяет только собственный lifetime; shared namespace/
persistence/authenticated descriptor setup/routing ещё external. Never lend its
stream as image RX. ACK after copy, snapshot TAKEN_UNVERIFIED one time/owned;
codec/descriptor SHA fields не integrity/authentication. Original independent
raw digest/signature/image/lease/deadline gates обязательны. Image RX не reset
после metadata. Discard не сбрасывает ID/time; context/clock sticky. Input/output
valid/disjoint/exclusive, no in-place/threads/DMA aliases. Limits1024/72/31 согласованы
с Motion verifier, не HMI16KiB. Separate ARM guard/import/frame/no globals и
host+sanitizers/role/fault tests обязательны; crypto/IDs/Flash/pins не добавлять.

## PR-07n — bounded metadata setup

Читать docs/STM32_METADATA_SETUP.md. Paired metadata image+1 ID из original
CLOSED image pool, single allocation/no wrap/no rollback; retain CLOSED fields
до clear. Setup owns pool до actual completed metadata TX / TAKEN RX close.
Borrow empty original image endpoints; poll their unchanged time/descriptor/
limits/context, не reinit или продлевать окна. MS172 separate codec; explicit
raw fragment mode не отключает legacy typed TU decoder и не даёт dispatch/auth.
Host test helper applies MS decode before upper receive. One take UNVERIFIED,
real independent signature/raw digest/image/lease/model/close остаются нужны.
Responder bounded CONFIRM retry после take; duplicates не reset clocks/sends.
No new crypto owner/heap/runtime/IDs/bitrate/Flash/pins/devices. Host-only fixtures
не ARM. Scope/import/frame/global/negative guards, text evidence обязательны.
Production authenticated identity/routing/persistence/staging/resources/installer
и actual board hardware gates остаются открытыми. No self-merge.

## PR-07o — shared channel

Читать docs/STM32_UPDATE_CHANNEL.md. Opt-in local queue/phase filter, no runtime.
One owned frame outbox/retained counters; last queued frame deadline even lower
TX IDLE. RX single strict TU/MS codec/no fallback/owned UNVERIFIED take. Wrong
phase/role ID no dispatch. Advance only locally idle; not upper protocol success
or external driver queue drain/auth/physical/install proof. Original upper
coordinators/CRC/independent crypto/lease/model/deadline/clean close обязательны.
Host helper explicit phases after real states + fixture queue drain; no tests
in ARM. No counter/time/reinit reset for recovery. No new bytes/IDs/driver/heap/
crypto owner/pins/Flash/device actions. Existing budgets unchanged; separate ARM
imports/exports/frame/no globals guard + negatives, text evidence обязательны.

## PR-07p — local egress custody

Читать docs/STM32_UPDATE_EGRESS.md. Owned bound channel TX/actual queue; no
external success/drain boolean. Exact queue owner/route/generation/serial local driver return,
no remote ACK/auth/physical claim. Claim survives timeout/cancel/uncertain;
cancel drops unclaimed only, late return reclaim never upper resume. No force
forget/reinit/counter/time reset; context/clock/exhaustion sticky. Current owner
time for completion events, no ISR callbacks. Existing independent crypto/lease/
model/image deadline gates mandatory. Host-only simulated adapter, no real
driver/runtime/IDs/bitrate/Flash/pins/heap/crypto owner/device or self-merge.
Actual adapter truth/reset/event queues/persistent identity/resources/physical/
installer open. New separate exact ARM imports/exports/frame/no globals+negative
guard; old budgets/dependencies unchanged, text evidence required.

## PR-07q — driver event inbox

Читать docs/STM32_DRIVER_EVENTS.md. Own actual egress + event FIFO, no external
success/drained bool. Post copies only; full BUSY retains external report for
retry, no event/claim drops. Current-time service polls original windows then
consumes <=1 event; separate poll consumes none. Begin/claim/phase wait actual
inbox; cancel keeps inbox+claim, clear requires actual consumption/terminal return.
No timestamp/reinit/counter/time reset; context/clock/exhaustion sticky. Serialized
one owner only, NOT concurrent/ISR/RTOS/driver truth or physical/install authority.
Host-only delayed event adapter/signed chains; all old modes/upper crypto/lease/
model/deadlines/budgets/SDK pins remain. New mode fragment total256 before init,
old128/progress8/frame160 and all upper windows unchanged. Actual synchronization/
provenance/reset/persistence/routing/resources/runtime/hardware/install remain open.
Separate exact ARM guard/negative checks/text evidence mandatory. No devices/merge.

## PR-07r — SPSC completion mailbox

Читать docs/STM32_COMPLETION_MAILBOX.md. C11 one producer post / one consumer
other APIs; immutable producer binding, external init publication/stable lifetime/
stop+join. No live copy/move/reinit/reset/flush. Release/acquire protects owned
copies and reuse; always-native uint32 atomic compile gate + ARM no-helper/DMB
inspection. Actual target ISR/RTOS/cache/DMA/driver truth remain unverified.
Bound consumer honors actual mailbox/pending/inner custody, current-time service
<=1, retains pending until lower admission. Full retains external report/retry;
cancel/clear never forget ownership, IDs/phase/time/atomic positions retained.
Empty is observation, not producer-stop/physical drain. Original crypto/lease/
model/image/close gates mandatory; all old modes/budgets/SDK pins unchanged.
Host pthread/TSan tests never enter ARM/runtime. Separate imports/exports/frame/
no globals/native atomic guard+negative cases/text evidence mandatory. No actual
hardware/identity/persistence/routing/resource/install authority/devices/merge.

## PR-07s — owned driver dispatch

Читать docs/STM32_DRIVER_DISPATCH.md. One protocol actor owns actual completion/
frame ledger; one driver actor take/check/report/retry. Publish init before both,
stable lifetime/stop+join; no live copy/move/reinit/flush/inner mutable calls.
Release/acquire slot publication and return; driver never reads protocol mutable
state, owner never reads driver-private fields. Take returns zero-payload token;
read time AFTER take, check original admission/residency before frame exposure.
Software check/revocation not atomic hardware cancellation/physical inhibit.
Exact ticket, no implicit-current callback; full retains first report for retry,
no overwrite; uncertain keeps claim. Slot reuse needs actual consumer cleanup
AND driver RETURNED. Cancel preserves untaken/taken/pending/claim; explicit driver
terminal return mandatory, no force-forget. Clear retains IDs/phase/time/atomic
positions and cannot reset private driver clock fault. Independent crypto/lease/
model/image/close gates and all old modes/budgets/SDK pins preserved. Host pthread/
TSan only, no target backend/ISR/RTOS/cache/DMA/clock/truth approval. Separate exact
ARM/import/export/frame/global/native-atomic guard+negatives/text evidence required.
No devices/SWD/UART/reset/Flash/CAN/motion/self-merge/release.

## PR-07t — bounded owned frame ingress

Читать docs/STM32_FRAME_INGRESS.md. One driver offer/retry/lost, one consumer
stage/check/empty, immutable route/generation; externally publish init/stable
lifetime/stop+join. No live copy/move/reinit/reset/flush/clear or private aliases.
Full retains first copied frame/time; BUSY new input+original captured retained
externally or lost reported. captured separate from fresh now; retry/reoffer
never refreshes original age. Stage returns payload-free token; read clock AFTER
acquire then exact check. FRAME unverified; other outputs zero. Clock/expiry/
overrun/exhaustion sticky, no force recovery. Empty not producer-stop/phase-cutover/
backend drain. No channel phase owner/real driver/ISR/RTOS/cache/DMA/clock proof.
Upper polls/receive CURRENT time and independent crypto/lease/model/close gates
unchanged. Actual signed helper serialized, cannot prove concurrent cutover.
Separate ARM/native atomic/import/export/frame/no globals guard+negative tests,
host/sanitizers/TSan/text evidence required. No devices/Flash/pins/runtime/merge.

## PR-07u — acknowledged RX pause and bound owner

Читать docs/STM32_INGRESS_OWNER.md. Own actual ingress/channel RX; one driver/
one protocol actor, externally publish init/stable lifetime/stop+join. No inner
mutable calls/live copy/move/reinit/flush/reset. Capture permit before input,
retain old epoch/time through external BUSY; no retagging. Exact pause ACK after
actual pending publication; actual ingress/staged/RX drain required for advance.
One sequential phase per pause, partial RX may resume same phase; fresh epoch,
retained IDs/counters/time/atomic positions. Failed RX copies STATE-retire only,
never dispatch. Recover only lower fragment timeouts after ACK+actual ingress
drain/no ingress fault, no upper deadline reset. Sticky clock/context/loss/age/
exhaustion remain closed. Software ACK not physical backend/peripheral/IRQ/DMA/
remote drain. Original independent crypto/lease/model/close gates remain.
Host concurrency/signed chains/TSan and exact ARM/native atomic/import/export/
frame/no-globals+negative/source/scope/text evidence mandatory. No devices,
Flash/pin/runtime/identity/install authority or self-merge/release.

## PR-07v — threaded signed HOST composition

Читать docs/STM32_THREADED_LINK.md. Новый pthread helper только NOT CROSS/HOST.
Protocol/crypto caller + dedicated driver actor, concurrent RX; TX publish before
wake, common clock frozen per turn, no CPU/target scheduler claim. No target API
under HOST mutex. Public driver APIs/immutable bindings/private owned copies only.
Original permit/time retained for BUSY capture; external copy blocks pause ACK,
no retag/drop/flush. Actual ACK+actual ring/staged/held/RX/TX drain and old upper
states remain gates. Stop/join never synthesizes return or clears claim; original
image expiry cannot revive after late cleanup. All older modes/11 ARM archives/
SDK pins/crypto/lease/model/close unchanged. Host/sanitizers75/standalone49/TSan8+1,
strict analyzer23+3/guards/source/scope/text evidence mandatory. No target driver/
ISR/RTOS/cache/DMA/clock/identity/resources/install/physical/device/merge/release.
