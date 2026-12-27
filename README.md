# TV4 CNC

## Стенд на 26 декабря 2026

На Waveshare установлен `b54cfb7` с microSD и просмотром программ, на STM32
остаётся отдельный стендовый профиль CL57 `2181ff6`. Владелец проверил вращение
отдельного двигателя в обе стороны и останов. Экран стенда формирует реальные
команды приводу. Программы с microSD открываются только для просмотра.

[Статус и ограничения](docs/HARDWARE_STATUS.md) · [Проверка CL57](docs/CL57_BENCH.md) ·
[Файл для просмотра](examples/microsd/TV4TEST.NC) ·
[Работа с картой](firmware/esp32-hmi/README.md#просмотр-программ-с-microsd)

## История проверок, 25 ноября 2026


В этом сеансе на Waveshare оставили **bench.4, OTA1 VALID** (`6c7b1d5`, ESP-IDF 6.1.1).
После диагностического сеанса исходные factory/otadata возвращены, все 16 МиБ
сверены вне NVS; владелец подтвердил главный экран, касания и Wi-Fi.
STM32F407 тогда работал на проверенной ee7d179.

[Bench.5](https://github.com/avlyubimov/TV4-CNC/releases/tag/v0.1.0-bench.5)
опубликован от main `0dbc1e9`: шесть сборок с утверждёнными настройками на двух
SDK, две побайтово равные пары кандидатов, 12 файлов проверены обратным
скачиванием, подписью и SHA-256; CI тега 17/17 PASS.
[Программные проверки](docs/evidence/build/esp32-ota-bench5/README.md).

[Аппаратный сеанс bench.5](docs/evidence/hardware/2026-11-25-esp32-bench5/README.md):
контроль 37/37, подписанные CHECK/INSTALL и ресурсы PASS. После операторского
перезапуска RTCWDT/watchdog_boot=1 остановили приёмку, поэтому выполнен один
полный возврат bench.4. Причина ещё не установлена.
[Диагностический software restart без INSTALL](docs/evidence/hardware/2026-11-25-esp32-restart-f819955/README.md) source `f819955`
прошёл один раз: reset_reason=1→3, watchdog_boot=0, 90 секунд наблюдения, 36/36 guards
на обоих запусках. Исходные factory/otadata возвращены и все 16 МиБ сверены вне
NVS; bench.4 оставлен OTA1 VALID, UART health PASS. Это не исправление прежнего
post-INSTALL отказа: следующий шаг — маркеры в настоящем настроенном OTA-пути.
[Оба SDK, 313 host/313 sanitizers и CI 34+17](docs/evidence/build/esp32-restart-diagnostics/README.md)
PASS. UI временного образа не наблюдался; работу возвращённого bench.4
подтвердил владелец. Защитные проверки строгие.

Новая policy .4→.5 утверждена только для стендов до 27 ноября, 08:00 Asia/Almaty.
На оставленном bench.4 прежний период OTA истёк. Production policy и бюджет,
поиск версий, независимая потеря RF/AP/питания, runtime 5.3.2, FPS/latency,
физический CAN и движение ещё не приняты.
[Следующий этап](docs/NEXT_STAGE.md), [аппаратный статус](docs/HARDWARE_STATUS.md),
[бэкапы](docs/BACKUP_STATUS.md).

## История программной подготовки

Текущий P0 после main610f174/PR #55: первый настоящий
[STM32F407VG HSI bench ELF/BIN](docs/STM32_FIRST_IMAGE.md) с memory/vector
checks, RAM/SWD diagnostics и watchdog подготовлен к отдельно разрешённому
стенду. [Программные проверки](docs/evidence/build/stm32f407-first-image/README.md),
[установка и восстановление ST-Link](docs/STM32_STLINK_RUNBOOK.md).
Аппаратный запуск F407 ещё не выполнен, движения/CAN/Flash writer нет.
Артефакты создаются локально, CI сохраняет текст; публичный binary release
не разрешён. Следующие абзацы до общей архитектуры — история слитых этапов.


PR-07v от main `5e76626`: [подписанный threaded HOST link](docs/STM32_THREADED_LINK.md)
передаёт full signed update через отдельный driver pthread и concurrent RX.
Host75/sanitizers75/standalone49/TSan8+1 PASS; upper windows, independent crypto/
lease/model/close и все ARM budgets прежние. Software ACK/stop/join не physical
backend drain; target port/identity/resources/runtime/install/hardware gates open.
Устройств не касались; текущий ESP32 ordinary8f0d899, Flash/pins не менялись.

Слитый PR #53, PR-07u от main `bc35a37`: [подтверждённая пауза приёма](docs/STM32_INGRESS_OWNER.md) связывает actual
ingress и channel RX. Смена фазы ждёт exact driver ACK и actual pending/staged/
ring/RX drain; resume выдаёт новую epoch без сброса clocks/counters/IDs.
Только lower fragment timeout восстанавливается после ACK+cleanup; sticky faults
и original upper deadlines сохраняются. Software barrier не peripheral/IRQ/DMA/
remote drain. Target port/identity/resources/runtime/install/hardware gates открыты.

Слитый PR #52, PR-07t от main `25e635c`: [очередь входящих кадров](docs/STM32_FRAME_INGRESS.md) добавляет bounded owned
SPSC capture/stage/fresh-check, сохранение original capture time при full/retry
и sticky clock/expiry/overrun/exhaustion. Host71/sanitizers71/standalone45/TSan6
PASS. ARM1060text/data0/bss0/frame48 отдельно, прежние budgets/SDK pins сохранены.
FRAME не verified; empty не producer-stop/phase-cutover. Реальные target port/
clock/backend/identity/runtime/installer и hardware gates открыты. Устройств не касались.

Слитый PR #51, PR-07s от main `db50840`: [owned driver dispatch](docs/STM32_DRIVER_DISPATCH.md) связывает actual
claimed frame, bounded publication/take/fresh check и correlated return. Untaken/
taken jobs и первый pending report сохраняются при cancel/timeout/full. Host68/
sanitizers68/standalone42/TSan4 PASS. Software revocation не physical inhibit;
target ISR/RTOS/cache/DMA/clock/backend и аппаратные gates открыты. Устройств не касались.

Слитый PR #50, PR-07r от main `2c6fd1c`: [SPSC completion mailbox](docs/STM32_COMPLETION_MAILBOX.md) добавляет bounded
атомарную передачу owned reports от одного producer к одному consumer и actual
bound owner. Host65/sanitizers65/standalone39, ThreadSanitizer2/2 PASS. Это C11
software contract; target ISR/RTOS/cache/DMA/driver truth и аппаратные gates ещё
не подтверждены. Аппаратных операций не выполняли.

Слитый PR #49, PR-07q от main `efa2727`: [очередь событий завершения](docs/STM32_DRIVER_EVENTS.md) связывает actual
egress и owned event FIFO. Full означает backpressure/retry; current-time service
обрабатывает максимум1 event, не продлевает deadlines. Host61/sanitizers61/
standalone35 PASS. Это serialized software API; реальные ISR/RTOS/driver/reset,
identity/runtime/install и аппаратные gates остаются открытыми. Аппаратных операций не выполняли.

Слитый PR #48, PR-07p от main `555007d`: [bound TX egress/driver tickets](docs/STM32_UPDATE_EGRESS.md)
добавляет bounded frame ledger и owned channel TX. Phase advance ждёт actual
correlated local driver returns; timeout/uncertain сохраняют held claim. Host59/
sanitizers59/standalone33 и independent signed chains проходят. Это local
ownership contract, не real driver/remote ACK/auth/physical/install proof.
Hardware facts/blocks прежние; устройств нет, Flash/pins не назначены.

PR-07o от main `389de77`: [shared update channel](docs/STM32_UPDATE_CHANNEL.md)
объединяет TU/MS в одном bounded software link с retained counters, owned frame
queue и local phase/role filters. Host56/sanitizers56/standalone30 и independent
signed chains проходят; original image windows/verifier/lease/model/close прежние.
Local queue empty не remote delivery/flush/auth/install proof. Runtime/driver/
identity/resources и все hardware blockers остаются открытыми; устройств нет.

PR-07n от main `d18cf93`: [metadata setup/shared namespace](docs/STM32_METADATA_SETUP.md)
связывает original CLOSED image negotiation, live empty image endpoints и
metadata DATA. Paired ID выделяется из общего volatile pool, raw MS exchange
проверен с потерями всех фаз, complete metadata endpoints закрывают pool.
Host54/sanitizers54/standalone28, independent verifier/lease/model/close прежние.
Это software local contract; authentication/persistent identity/runtime/installer
и все physical F407 blockers открыты. Устройств не касались.

Развиваемая система ЧПУ для ТВ-4-07-20 КА с сохранением ручного управления.
**Инженерный прототип: реальное управление приводами ещё не реализовано
и не введено в эксплуатацию.** Существующий HMI продолжается, не создаётся заново.

## Архитектура и оборудование

- ESP32-S3 Waveshare ESP32-S3-Touch-LCD-7 Rev 1.2: 800×480, RGB LCD/GT911,
  Flash 16 МБ, PSRAM 8 МБ по сообщению ROM/esptool. ESP-IDF 6.1.1, LVGL 9;
  5.3.2 — проверенный резерв. HMI, Wi-Fi, будущие microSD и OTA.
- Motion: **DevEBox STM32F4VX_M Ver. 2.0 получена**, владелец уточнил STM32F407VGT6;
  владелец подтвердил SWD/ST-Link V2, Cortex-M4r0p1, ID0x101f6413, Flash1024KiB,
  3,252V и backup1048576bytes/vector structure PASS. Package/RAM/CCM/HSE/
  секторы/pinout/GPIO/CAN ещё требуют проверки. STEP/DIR будет на таймерах STM32,
  не на ESP32. PR #7 core/host tests сохранены; явный P0 bench image программно подготовлен.
- Blue Pill STM32F103C8T6 — отдельный bench: владелец подтвердил ST-Link V2,
  OpenOCD 0.12.0, SWD/64 КиБ Flash и локальный backup. Не замена F407.
- Один closed-loop NEMA23 заказан и ещё не получен; второго двигателя и
  CAN-трансиверов нет. Механика/энкодеры/приводы не введены в эксплуатацию.

Доказательства и неизвестные: [аппаратный статус](docs/HARDWARE_STATUS.md),
[открытые вопросы](docs/OPEN_QUESTIONS.md). Независимый аппаратный E-stop и
блокировки ручного/CNC режима обязательны; сенсорный STOP их не заменяет.

## Текущее состояние

В main есть simulation-only HMI, инструменты, журнал/диагностика, Wi-Fi с
сохранением профилей и стартовый экран. Обе версии SDK × headless/rev12
проверяются CI. Фото владельца подтверждают изображение HMI и список сетей;
на b93cf3b подтверждены базовые касания, удобная клавиатура, показ пароля и
Wi-Fi/DHCP. Полный GT911/FPS/touch-to-display/soak ещё не подтверждены. Фабричный backup 16 МиБ сохранён и SHA-256
проверен; restore не испытан. Бэкапы/пароли/окружения не включены в Git.

В main слиты PR #5 (координаты/Wi-Fi), #6 (архитектура), #7 (STM32 foundation),
#8 (HMI диагностика), #9 (OTA verification) и #10 (native manifest policy), #11 (image stream), #12 (HTTPS/envelope). Их слияние не подтверждает
аппаратные испытания или готовность установки OTA.

## Продолжение разработки

1. Прочитать [AGENTS.md](AGENTS.md), [архитектуру](docs/ARCHITECTURE.md),
   [roadmap](docs/ROADMAP.md) и scoped AGENTS изменяемого модуля.
2. Проверить main/открытые PR/CI, определить короткую задачу и критерии.
3. Изменять в отдельной ветке; PR с проверками, ограничениями и откатом.
   Merge, прошивка, релиз и необратимые настройки — только с соответствующим
   отдельным разрешением владельца.

PR #13 слит: [read-only OTA session](docs/OTA_SESSION.md), без runtime UI/install.
Разрешённая USB-запись b93cf3b и [первый аппаратный baseline](docs/evidence/hardware/2026-11-18-b93cf3b/README.md)
выполнены. [PR-04f: PSRAM workspace](docs/OTA_MEMORY.md) и PR #16 слиты.
[Разрешённый memory bench 1c38d1e](docs/evidence/hardware/2026-11-18-1c38d1e-psram/README.md)
прошёл три цикла allocation/pattern/release; это историческая проба.
PR #18 добавил [проверку времени TLS](docs/TLS_TIME_GATE.md). [PR-04i: SNTP source](docs/SNTP_SOURCE.md) слит. Текущий
[PR-04j: отдельный UTC/TLS bench](docs/UTC_TLS_BENCH.md) запускает проверки
только в специальном diagnostic image, не в обычном HMI.
[19 ноября b085abb испытан](docs/evidence/hardware/2026-11-19-b085abb-utc-tls/README.md):
SNTP PASS, TLS context allocation FAIL (insufficient memory). На плату возвращён
ordinary rev12 b085abb. [Исправление TLS allocator/X.509 dates](docs/TLS_MEMORY_REVIEW.md)
слито в PR #22; [повторный test1bfc7e2](docs/evidence/hardware/2026-11-19-1bfc7e2-tls-psram/README.md)
дал SNTP/verified HEAD200 PASS. На завершение той пробы вернули ordinary rev12 1bfc7e2;
владелец подтвердил HMI/touch/Wi-Fi. Актуальная запись/следующий test — ниже.
Internal heap/stack запас остаётся ограниченным,
production TLS/OTA gate требует review; остальные
[аппаратные проверки](docs/HMI_BENCH_GATE.md) также открыты.

## Обязательные следующие подсистемы

PR #29–33 DATA/admission/handoff/model preflight/completion слиты в main `455ccc6`.
[PR-07e completion/outcome](docs/STM32_UPDATE_OUTCOME.md) связывает
проверку signed image с clean lease close и bounded доставкой исторического
результата/ACK отправителю. Pending cleanup не даёт success, quarantine не
забывает resource. Peer report не аутентифицирован и не разрешает install/motion.

В PR #34 слит [PR-05b release policy review](docs/RELEASE_POLICY_REVIEW.md): strict
Unicode/Base64, общий signed C/Python corpus, версии/каналы/component/local-context
проверки. Это не production Motion manifest, назначение версий/ключей или installer.

Слитый PR #35 [PR-08a: сведения о ПО](docs/FIRMWARE_INFO_UI.md):
«Параметры» → Wi-Fi / «ПО и обновления», local build/SDK/profile с явным
provenance, неизвестные STM32/CAN версии. Проверка/установка обновлений ещё не
настроены; сетевого updater или записи Flash этот экран не запускает.

Слитый PR #36: [PR-07f logical update negotiation](docs/STM32_UPDATE_NEGOTIATION.md).
Fresh IDs/boot pair, bounded четыре сообщения и одноразовые параметры DATA
проверены вместе с independent crypto/model/close/outcome. Это host/ARM foundation,
без runtime CAN/identity provider/installer; hardware gates сохраняются.

Слитый PR #37 от main `3381236`: [PR-07g independent release binding](docs/STM32_RELEASE_BINDING.md).
Новый отдельный Motion draft связывает signed release/component version/channel/
source commit с target/profile/image, использует прежний crypto/arena/stream и
отклоняет unknown local context. Host33/sanitizers33/standalone10;2745 SemVer
comparisons — историческая приёмка PR #37.

Слитый PR #38 от main `c17e89c`: [PR-07h release handoff](docs/STM32_RELEASE_HANDOFF.md).
Signed15-field release связан с live lease/owner/RX/deadline/vector checks и
completion/outcome через общие алгоритмы. Host34/sanitizers34/standalone11 PASS;
legacy API/footprint и workspace сохранены. Нет production bundle/context,
runtime caller/CAN/Flash installer или новых аппаратных действий.

Слитый PR #39 от main `2ea51b6`: [PR-07i RAM staging source](docs/STM32_STAGING_SOURCE.md).
Ограниченный caller buffer, ACK после copy, запрет writes/discard при lease,
monotonic tokens/high-water и проверка через реальные signed chains. Host36/
sanitizers36/standalone13 PASS. Volatile RAM не выбирает production medium,
не подтверждает RAM F407 и не добавляет runtime/Flash/device actions.

Слитый PR #40 от main `2c06cdc`: [PR-05c offline release review](docs/RELEASE_COHORT_REVIEW.md).
Независимые signed HMI/Motion документы и полные images сверяются по local
selection/source/channel, descriptor и prospective peer range. HMI-only допустим.
Host38/sanitizers38/standalone13 PASS; report metadata-only, все authority gates
закрыты. Production bundle/context/installer и аппаратная проверка ещё открыты.

Слитый PR #41 от main `aa06833`: [PR-05d build binding audit](docs/RELEASE_BUILD_BINDING.md).
Unsigned CI candidate связывается по explicit external pin/full image/ELF с
тем же signed cohort. Factory/A-B и test/ordinary profile mismatch отображаются
как blockers; metadata pin не CI/source attestation. Новый audit всегда blocked,
все install/publish gates закрыты. Старые CLI reports/firmware/settings прежние.

Слитый PR #42: [PR-07j update byte codec](docs/STM32_UPDATE_WIRE.md).
Отдельная bounded opt-in library переводит existing negotiation/DATA/outcome
messages в canonical LE bytes без C padding/tail. Golden12, malformed/token
corpus и8 signed RAM chains проверяют путь; host42/sanitizers42/standalone16.
Это experimental draft, без CAN driver/IDs/bitrate/fragmentation/runtime или
установки. Все independent crypto/lifetime/physical/hardware gates сохраняются.

Слитый PR #43: [PR-07k bounded fragments](docs/STM32_UPDATE_FRAGMENTS.md).
Отдельный opt-in слой вокруг codec: bounded buffers/counters, порядок/повторы,
таймауты, queue backpressure и single take. Host45/sanitizers45/standalone19,
100000 fault chains и8 actual signed RAM chains. Production CAN identity/
routing/metadata transport/driver/runtime/installer ещё не реализованы;
аппаратных действий/новых измерений нет. [Evidence](docs/evidence/build/update-fragments/README.md).

Слитый PR #44: [PR-07l общая шкала времени](docs/STM32_UPDATE_TIMING.md).
Ограниченный host test link связывает fragment/queue delays и logical deadlines
на одних часах:34 DATA scenarios,8 signed chains и отказы подписи/expired DATA.
Host47/sanitizers47/standalone21, embedded code/ARM footprint прежние. Это не
измерения CAN/CPU или production runtime driver. [Evidence](docs/evidence/build/update-fragment-timing/README.md).

Слитый PR #45 от main `7640f43`: [PR-07m metadata transport](docs/STM32_METADATA_TRANSPORT.md).
Отдельный metadata DATA ID и bounded container raw document/signature/key ID,
copy-before-ACK и один owned UNVERIFIED snapshot.8 signed RAM chains используют
доставленные bytes после wipe producer; signature/raw digest/expired image RX
refusals сохранены. Host50/sanitizers50/standalone24. Setup/identity/runtime/
installer/physical gates ещё открыты. [Evidence](docs/evidence/build/update-metadata-stage/README.md).

[OTA ESP32 A/B и F407 по CAN](docs/OTA_ARCHITECTURE.md),
[GitHub Releases/подписи/owner approval](docs/RELEASE_PROCESS.md),
STM32 foundation, microSD/FAT32 и единый экран «Параметры → Обновления»
запланированы отдельно. Пока не заявляются реализованными. Автопроверка
обновлений допустима, автоматическая установка без оператора — нет.

Пользовательский интерфейс MVP — русский ru-RU, централизованные строки;
kk-KZ/en-US предусмотрены архитектурно, но не включены частично.

[PR-04l: TLS memory/stack headroom](docs/TLS_HEADROOM.md) уменьшает только
HTTP RX и собственный frame diagnostic worker.
[Headroom test8f0d899](docs/evidence/hardware/2026-11-19-8f0d899-headroom/README.md)
дал HEAD200 PASS,internal window min5307/worker watermark1840bytes. Теперь на
плате **ordinary rev12 8f0d899**,owner HMI/touch/Wi-Fi PASS; production budget открыт.

[PR-04m: resource-checked OTA session](docs/OTA_RESOURCE_GUARD.md) добавляет
проверки local heap/stack policy на границах read-only сессии, без runtime
caller/production floors. На плате остаётся ordinary8f0d899.

[PR-05a: review-кандидаты сборок](docs/BUILD_CANDIDATES.md) связывают clean
source SHA/tree, app/ELF/config hashes и точный SDK/profile; CI сохраняет
проверяемый metadata-only artifact каждого из8 вариантов. Actions закреплены
полными SHA. Подпись/публикация binary/релиза и установка ещё не включены.

[STM32 startup foundation](docs/STM32_STARTUP.md) продолжает mainb19a40b после
PR #1–27: owner SWD facts, generic init/reset/no-I/O и synthetic link/fault tests.
Реальная board memory/vector/clock map и CAN bootloader ещё не утверждены;
следующая последовательность — [NEXT_STAGE](docs/NEXT_STAGE.md). Плата не прошивается.

PR #28–30 со startup, [update transport](docs/STM32_UPDATE_TRANSPORT.md) и
crypto admission слиты. Host/LVGL27 suites и sanitizers27 проверяют текущую
ветку с completion/outcome; [evidence](docs/evidence/build/stm32-update-outcome/README.md).
Это software foundation, без физического CAN, Flash writer и board bootloader.
