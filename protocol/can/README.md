# CAN: стендовый heartbeat и подготовка update transport

В описанном ниже историческом макете транспорт был виртуальным.
На изолированном стенде 22 декабря два узла подтвердили физический обмен из RAM.
Отдельный постоянный профиль переиспользует формат четырёх байт и выделяет
ID `0x6E0` на 500 кбит/с только для диагностики этого стенда.
[Подключение, сборка и приёмка](../../docs/CAN_HEARTBEAT_BENCH.md).

PR-07u: [acknowledged RX owner](../../docs/STM32_INGRESS_OWNER.md) связывает
actual ingress/channel RX и ждёт exact driver pause ACK + actual owned drain
перед сменой phase. Resume сохраняет clocks/counters/IDs, выдаёт fresh epoch.
Это software barrier; actual backend/peripheral/IRQ/DMA/remote stop не проверены.

PR-07t: [bounded owned frame ingress](../../docs/STM32_FRAME_INGRESS.md) добавляет
SPSC RX copies/original capture age/retained full retry и sticky loss/fault.
Stage token не содержит payload; fresh check выдаёт owned UNVERIFIED frame.
Signed HOST path также использует слитые [dispatch](../../docs/STM32_DRIVER_DISPATCH.md)
и [completion mailbox](../../docs/STM32_COMPLETION_MAILBOX.md). Нет реального
CAN/ISR/RTOS/cache/DMA/clock/runtime или producer-stop/phase-cutover approval.

PR-07m: [opt-in metadata container/RX](../../docs/STM32_METADATA_TRANSPORT.md)
переносит raw document/signature/key ID через отдельный logical DATA stream.
Original image ID/binding и metadata ID различаются, high-water/time сохраняются.
Snapshot UNVERIFIED, actual raw SHA/signature проверяет прежний independent
engine. Descriptor setup local input; no new wire kinds/IDs/driver/runtime.

PR-07l: [HOST-only shared-clock fixture](../../docs/STM32_UPDATE_TIMING.md)
проверяет очередь/потери/whole-message retries/deadlines на одной шкале вместе
с existing logical transport и actual signed RAM admission. Нового driver,
production timing/defaults/identity/metadata transfer/runtime здесь нет.

PR-07k: отдельный opt-in [fragment/reassembly draft](../../docs/STM32_UPDATE_FRAGMENTS.md)
вокруг codec. Максимум8bytes envelope,4byte header +chunk, single bounded buffer,
retained counters, explicit local route/generation, deadlines/backpressure/take.
Local identity не serialized/authenticated, production IDs/routing/driver и
metadata transport не реализованы. Existing logical/crypto/lease gates прежние.

PR-07j добавляет отдельный opt-in [byte codec draft](../../docs/STM32_UPDATE_WIRE.md),
не runtime CAN driver:8 existing message kinds, canonical LE, max286bytes,
strict shape/length и failure zeroing. CRC/session/crypto проверки остаются
в прежних слоях. PR-07k добавляет experimental fragments/reassembly; production
adoption/IDs/bitrate/пины не назначены. Ниже сохранён исходный heartbeat/typed transport contract.

CAN ID, скорость и аппаратный драйвер не назначены. Передача всегда возвращает false.
`model_receive` принимает только тестовый heartbeat: ровно 4 байта
[версия=1, sequence uint8, reserved=0, reserved=0]. После первого пакета требуется
следующий sequence по модулю 256; повтор/пропуск защёлкивает FAULT.
Таймаут 500 мс от подключения либо последнего принятого пакета; время uint32 ms,
вызывать tick регулярно, интервал меньше половины диапазона uint32.
Reconnect и ACK никогда не переводят в READY. Никаких команд движения/авторизации
в MVP нет. Реальный протокол требует отдельного согласования и тестирования.


## Production protocol и обновления — ещё не реализация

Трансиверы пока отсутствуют. Negotiation/capabilities, machine state,
coordinates/frames/units, RPM/feed, fault codes, command ACK/reject и FW transport
будут отдельной версионированной спецификацией. Её версия не назначается
по байту 1 текущего mock heartbeat. CAN ID/bitrate/GPIO не распределены.

CAN bootloader требует session/sequence/offset/length/integrity, bounded
fragmentation/ACK/retry, подтверждённого safe state, полного SHA и подписи
в самом F407 bootloader. Пока только план/host моделирование, без Flash driver
и без физической передачи. CAN не является safety chain.

PR-07f: [logical fresh negotiation](../../docs/STM32_UPDATE_NEGOTIATION.md),
REQUEST/OFFER/ACCEPT/CONFIRM, volatile identity pool и one-time transport setup.
Нет production wire/entropy/persistent identity/authentication; реальные
версии/IDs/bitrate/GPIO по-прежнему не назначены. DATA APIs не меняются.

## PR-07a: логический update-сеанс на ПК

[update_session.h](update_session.h) и [контракт](../../docs/STM32_UPDATE_TRANSPORT.md):
portable sender/receiver, stop-and-wait, explicit limits, CRC-32C, двухфазный
consumer/ACK, bounded retries, stale-session/reorder/deadline failure tests.
Нет wire format, CAN driver/IDs/bitrate, Flash, подписи, COMMIT или jump.
Конечный статус — COMPLETE_UNVERIFIED, не доверенная/установленная прошивка.
Модуль независим от motion, вызывается только memory host tests.

```bash
cmake -S protocol/can -B build-update-host -G Ninja
cmake --build build-update-host
ctest --test-dir build-update-host --output-on-failure
```

Новых embedded зависимостей нет; стандартный OpenSSL3 нужен только host SHA
oracle. Отдельная ARM compile-only библиотека использует уже закреплённый
toolchain из STM32 foundation и не создаёт board image.

[AGENTS.md](AGENTS.md), [OTA architecture](../../docs/OTA_ARCHITECTURE.md),
[открытые решения](../../docs/OPEN_QUESTIONS.md), [roadmap](../../docs/ROADMAP.md).

### Изолированный стенд CL57

Только для пары специальных профилей из [инструкции](../../docs/CL57_BENCH.md).
CAN 500 кбит/с, heartbeat 0x6E0 сохраняется. Два дополнительных стандартных
кадра DLC 8, LE, формат определён в cl57.h. Контроллер передаёт 0x6E2 раз в
40 мс (состояние, направление, TIM4, частота, ticket, число импульсов).
Панель отвечает 0x6E1 (версия C1, операция, ticket, частота, sequence, резерв 0).
Профиль C2 использует отдельные ID: команда 0x6E3 (версия 0xC2), отчёт 0x6E4.
В первых двух байтах отчёта C2 биты 0–10 содержат частоту Гц, бит 11 — TIM4,
бит 12 — направление, биты 13–15 — фазу. Различение форматов идёт по CAN ID
до декодирования. В C1 остаётся старший маркер, частота занимает биты 0–9.
Смешанная пара сохраняет heartbeat, но управление недоступно. Кадры STOP
между профилями также не передаются. Смена версии только при снятом питании
драйвера и проверенной независимой цепи останова.

C3 сохраняет DLC 8, heartbeat и 500 кбит/с. Запрос 0x6E7, версия 0xC3,
статус 0x6E8. Обмен только между соответствующими сборками CL57 C3.
Первое слово статуса LE имеет два формата. Бит 15 обозначает работающий
таймер, бит 14 — обратное направление. При работающем таймере бит 13
обозначает торможение, бит 12 равен нулю, биты 0–11 кодируют 100–3000 Гц.
При выключенном таймере бит 12 равен единице, биты 0–2 содержат фазу,
остальные свободные биты равны нулю. Недопустимое сочетание отклоняется.
Поля ticket и счётчика импульсов сохраняют разрядность и положение.
Фильтр контроллера и панель отсеивают кадры другой пары по ID.
Пуск требует STOP для синхронизации, ARM и отдельного START. Повтор, пропуск
последовательности или истечение 150 мс снимают разрешение. STOP принимается
с любым ticket. Поля последовательности служат проверке свежести. Шина должна
быть физически изолирована от посторонних передатчиков. Эти кадры не входят
в штатный профиль heartbeat и не предоставляют управление осями.
