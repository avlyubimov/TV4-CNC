# Аппаратный статус TV4-CNC

## 27 декабря 2026 · установленная пара CL57 C3

Обе платы загружены из одного коммита `1017b9c` при отключённом драйвере.
До записи два чтения каждой платы совпали. Образы восстановления и исходные
журналы хранятся приватно вне Git. Для C3 требуются [совместимые профили](CL57_BENCH.md).

| Узел | Образ и подтверждение |
|---|---|
| ESP32-S3 | ESP-IDF 6.1.1, factory 0x10000. Повторно прочитаны 16 МиБ. Приложение совпало, остальные данные до загрузки сохранились. За 25 с UART подтвердил версию, готовность LVGL 800×480 и heartbeat F407 без повторного сброса. |
| STM32F407VG | Проверены сектор 0 и сохранность остальной Flash чтением 1 МиБ. Первый снимок SWD — SYNC, два следующих — IDLE. Повторно 5/5 IDLE с меняющимся ticket, TIM4 выключен, счётчик STEP равен нулю. |
| Привод | На C2 `fecee7c` владелец сообщил о плавном ходе на всех опробованных частотах до 2000 Гц. После установки C3 владелец подтвердил работу стенда. Силовой тест C3 во время прошивки не выполнялся. Фактическая частота STEP, обороты вала и время останова на C3 не измерены. |

Снимки SWD получены с краткой остановкой ядра. По ним нельзя оценить задержки
CAN. Предел задания C3 — 3000 Гц, расчётная индикация STEP при 2000 имп/об —
2994 Гц и 89,82 об/мин. Проверка графика с реальной microSD остаётся отдельным шагом.

## 26 декабря 2026 · история установки CL57 и карты microSD

| Узел | Версия и метод проверки | Что подтверждено |
|---|---|---|
| Панель | `b54cfb7`, ESP-IDF 6.1.1, приложение в factory, 0x10000 | После 0849dd0 сохранены две копии 16 МиБ, приложение сверено побайтно, остальная Flash совпала до загрузки. В UART за 24 с видны версия, готовность LVGL и heartbeat F407. |
| Контроллер | `2181ff6`, отдельная сборка [CL57](CL57_BENCH.md), ST-Link | Два чтения 1 МиБ перед записью совпали, сектор 0 проверен, остальная память сверена. В покое SWD показал работающий цикл, ноль импульсов, таймер выключен. |
| Драйвер и двигатель | Стендовая пара с CL57, сообщения владельца при проверке `2181ff6` | Владелец подтвердил плавное вращение, останов по экранной кнопке и реверс на отдельном стенде. 400 Гц — задание. Скорость вала и длительность STEP приборами не измерялись. |
| microSD | Карта 8 ГБ в панели. Разовая утилита в RAM ESP32-S3, затем штатная загрузка `0849dd0` | Прочитана ёмкость 7 818 182 656 байт. [TV4TEST.NC](../examples/microsd/TV4TEST.NC) создан в корне, 149 байт сверены повторным чтением. Отображение исходника и графика на физическом экране ожидает подтверждения. |

Временная запись тестового файла происходила отдельно от основного приложения.
Браузер открывает карту для просмотра. В ветке есть более новые сборки для
симулятора и ESP32-S3, включая `f0783c9` (SDK 6.1.1 и 5.3.2, без загрузки на плату). На момент этой проверки на панели стояла `b54cfb7`.
Образы до и после записи, UART и данные карты остаются приватными.

Для приёмки механики нужны независимая аппаратная остановка, измерения сигналов
при сбросе и утрате связи, проверка направления и механических ограничений.
Состояние силового питания уточнять перед каждым аппаратным сеансом.
Воспроизведение программы с карты и передача её в контур движения отсутствуют.

## Предыдущие результаты по датам

## 23 декабря: общий каталог 0be78a7 оставлен на Waveshare

Waveshare Rev 1.2 дважды загрузилась из factory с `0be78a7` и прошла
самопроверку. Опрос GT911 без ошибок, Wi-Fi получил IPv4, приём CAN heartbeat
от STM32F407VG `1760254` подтверждён в обоих окнах. Все 16 МиБ проверены
по дайджесту, factory повторно прочитан и сверён побайтово.
[Аппаратный отчёт](evidence/hardware/2026-12-23-hmi-0be78a7/README.md).

Встроенный предпросмотр проверен в LVGL на ПК. Физические касания в
каталоге и чтение карты microSD ещё предстоит проверить.
[Программная проверка](evidence/build/esp32-catalog-2026-12-23/README.md).

## 23 декабря: панель a9048f7 загружена из factory — PASS

На Waveshare ESP32-S3 Rev 1.2 записано только factory-приложение `a9048f7`
из `main`, ESP-IDF 6.1.1, профиль `rev12-ota` с CAN heartbeat и просмотром
microSD. На STM32F407VG работает ранее проверенный CAN heartbeat `1760254`.

Проверены свежий снимок Flash 16 МиБ на двух физических NVMe, контрольная
сумма всей Flash после записи и побайтовое чтение factory 2 МиБ. После
загрузки прошла самопроверка, Wi-Fi получил адрес, панель приняла heartbeat
от STM32. Владелец подтвердил новый экран и появление даты и времени после
подключения к Wi-Fi. [Отчёт стенда](evidence/hardware/2026-12-23-hmi-a9048f7/README.md).

## 22–23 декабря: CAN между двумя платами из Flash — PASS

На момент завершения этого стенда STM32F407VG и Waveshare Rev 1.2 были
оставлены с CAN-профилями `1760254`. Два
устройства обменивались heartbeat на 500 кбит/с. HMI трижды показала потерю
и восстановление связи в журнале UART после остановки и возобновления
передачи F407. Владелец подтвердил значок CAN и статус контроллера на экране.

Считаны и сверены все 1 МиБ Flash STM32 и 16 МиБ Flash ESP32, исходные и
финальные снимки проверены на двух NVMe. Waveshare загружается из `factory`.
Образ `bench.5` сохранён в OTA1. Контрольный запуск вернул CAN и Wi-Fi.
Разъединение H/L, bus-off и измерение терминаторов остаются отдельными
проверками. [Отчёт стенда](evidence/hardware/2026-12-22-can-persistent/README.md).

## 22 декабря: физический обмен CAN из RAM — PASS

На изолированном стенде Waveshare Rev 1.2 и STM32F407VG обменялись восемью
запросами и восемью ответами на 500 кбит/с, с нулевыми счётчиками ошибок.
STM32 подключён через SN65HVD230 на PB8/PB9, Waveshare использует встроенный
трансивер и EXIO5. После сеанса обе платы вернулись к загрузке из Flash,
на HMI наблюдались bench.5 OTA1, RGB, GT911 и успешный self-test.
[Профили CAN heartbeat и границы стенда](CAN_HEARTBEAT_BENCH.md).

## 26 ноября: configured post-INSTALL trace — PASS

[PR #95](https://github.com/avlyubimov/TV4-CNC/pull/95), source `8b3db2f`:
[оба pinned SDK,334 host/334 sanitizers, source CI34 и40+40procedure groups](evidence/build/esp32-ota-restart-trace/README.md) PASS.
[Конечный стенд SDK 6.1.1](evidence/hardware/2026-11-26-esp32-post-install-trace/README.md)
закрыт за1333.173 с: control 37/37 → signed CHECK/INSTALL → операторский restart →
90.160 с passive boot21/21,17 samples reset_reason3/watchdog_boot0. Request/hook/noos
наблюдались наcore 1, affinity не задавалась. SESSION mininternal96739 байт,
PSRAM5903896, stack≥7072/12288, touch age≤20 мс; это не production budget/FPS/latency.

Свежие и финальные actual16МиБ/device verify/две физические NVMe-пары PASS;
неактивный OTA0 возвращён, published candidate/FF padding и native seq3/4VALID
проверены независимо, вся защищённая карта вне NVS совпала. Full recovery0.
**Bench.5 оставлен в OTA1 VALID**, UART закрыт; владелец подтвердил экран,
касания и Wi-Fi. Временной диагностики на плате нет; release/tag/ключ не создавались.

[Первый control-отказ source `2cae6c4`](evidence/hardware/2026-11-26-esp32-post-install-trace/attempt1.md)
сохранён: startup ROM printf перемешался с SDK log; строгий guard остановил
сеанс до сети, одна свежая full recovery к bench.4/verify/owner health PASS.
Исправлен только startup marker на serialized SDK logger; final hook/noos ROM-only.
Первоначальный RTCWDT bench.5 остаётся FAIL, причина не установлена. Один traced
PASS не отделяет instrumentation/timing/core placement/TLS/Flash/peripheral state.

Следующий P1 — сопоставимый конечный post-INSTALL запуск без instrumentation,
с прежними guards, независимым reset/slot/self-test/readback и сохранением
здорового опубликованного образа. Production policy/budget/discovery, RF/AP/power
loss, runtime 5.3.2 и physical FPS/latency открыты. Policy только до27 ноября2026
08:00 Asia/Almaty, без автоматического продления. F407ee7d179/CAN/motion/eFuse/
option bytes не открывались/не изменялись. Self-merge запрещён; активная очередь —
[NEXT_STAGE](NEXT_STAGE.md). Ниже история, не текущие аппаратные действия.

## 25 ноября: диагностический software restart без INSTALL — PASS

[Код и сборки](evidence/build/esp32-restart-diagnostics/README.md): source `f819955`,
owner merge PR #93/main d541baf; оба pinned SDK, 313 host/313 sanitizers,
CI source 34/main 17 PASS. [Аппаратный сеанс](evidence/hardware/2026-11-25-esp32-restart-f819955/README.md) SDK 6.1.1:
36/36 guards на обоих запусках, reset_reason=1→3, watchdog_boot=0; маркеры request/
shutdown_hook core0 → noos core1 и 90 секунд после сброса без host reset.
Свежие touch samples, RGB/GT911/PSRAM initialization и Wi-Fi PASS по UART.
Исходные factory/otadata восстановлены; реальные 16 МиБ до/после/verify/две NVMe
пары, равенство вне NVS PASS. Full recovery0, сеанс 1103,269 с закрыт, порт закрыт.
Bench.4 оставлен в OTA1 VALID; UART health PASS, владелец подтвердил главный
экран, касания и Wi-Fi после возврата. UI временного образа не наблюдался. F407 ee7d179 не открывался.

Прежний post-INSTALL RTCWDT bench.5 не воспроизведён без OTA, но причина
не установлена и первоначальный FAIL сохранён. Следующий P1 — сопоставимые
маркеры в настроенном signed CHECK/INSTALL-пути и независимая проверка
reset/slot/self-test/readback. Защиты не ослаблять; [активная очередь](NEXT_STAGE.md).
Нового release/tag нет; SDK5 runtime, production budget/policy, RF/AP/power
loss, физические FPS/latency, CAN и движение остаются открытыми.
Ниже история закрытых этапов.

## 25 ноября: bench.5 опубликован, RTC watchdog остановил приёмку

[Сборка и публикация](evidence/build/esp32-ota-bench5/README.md): source `0dbc1e9`,
шесть сборок с утверждёнными настройками, две равные пары кандидатов, 12 файлов
проверены обратным скачиванием; CI source/main/tag PASS.
[Аппаратный результат](evidence/hardware/2026-11-25-esp32-bench5/README.md):
контроль 37/37, подписанные CHECK/INSTALL и ресурсы PASS; после штатного
перезапуска RTCWDT/reset_reason=7/watchdog_boot=1 дали общий FAIL. Встроенный
self-test не заменяет независимую проверку watchdog или чтение Flash.
Один полный возврат свежего снимка 16 МиБ, verify и загрузка PASS. Оставлен
bench.4 OTA1 с исходными VALID-метаданными; владелец подтвердил экран, касания и
Wi-Fi. Сеанс закрыт, повторять его пакет нельзя. F407 ee7d179 не подключался.
Запланированная тогда диагностика закрыта выше; причина
неизвестна; production policy, потеря RF/AP/питания, runtime 5.3.2 и FPS/latency
ещё открыты. [Текущий план](NEXT_STAGE.md).

## 25 ноября: отказ по периоду OTA проверен, bench.4 сохранён

От main 10cd8cd / source 104fb06 завершён [отрицательный стенд истёкшего
контекста](evidence/hardware/2026-11-25-esp32-time-policy/README.md). Первый
сеанс 396.821 с остановлен на SNTP timeout; FAIL сохранён. Один отдельно одобренный
повтор 792.933 с на том же образе/политике/таймауте получил точные
TIME_REJECTED/TIME_RANGE/cleanup OK и service error24; все 45 boot/GT911/RGB/
PSRAM/resource/queue/touch guards PASS. Причина первого таймаута не установлена.

Исходные OTA0 и metadata восстановлены; второй VALID-сектор и OTA1 не писались.
Все 16 МиБ заново считаны, MD5/равенство вне NVS/две финальные NVMe-копии PASS;
full restore 0. **Bench.4 оставлен в OTA1 VALID**, UART закрыт, владелец подтвердил
экран/касания/Wi-Fi. Новая строка проверена реальным LVGL simulator; на плате
измерен error24 временного образа, его текст визуально не наблюдался. Новый UI
и прежний source fix отмены ещё не входят в оставленный неизменяемый релиз.

[290 host / 290 sanitizers, 16 новых worker-сценариев, два SDK и source CI 15](evidence/build/esp32-ota-time-refusal/README.md)
PASS. Hardware только ESP-IDF6.1.1; runtime 5.3.2/FPS/physical latency и production
budget не квалифицированы. F407 ee7d179/CAN/motion/eFuse/option bytes не трогали.
Исходное окно истекло 25 ноября 08:00 Asia/Almaty и не продлено; положительный OTA
требует нового решения о policy. RF/AP/power loss и production discovery открыты.

## Закрыто 24 ноября: отключение STA и повторная OTA без сброса проверены

От main `bf5c325` (после слитого PR #88) на неизменяемом `6c7b1d5` /
ESP-IDF 6.1.1 выполнен [реальный стенд отключения кнопкой Wi-Fi](evidence/hardware/2026-11-24-esp32-wifi-retry/README.md):
CHECK → INSTALL до КиБ → «Отключить» → transport failure/cleanup → окно без
связи → подключение сохранённой сети → новый CHECK → полный INSTALL.
Обе попытки — в одной загрузке принимающей `.3`, без промежуточного ROM/reset.
После штатного перезапуска self-test/VALID PASS. На плате оставлен **bench.4,
OTA1 VALID**; все 16 МиБ считаны и сверены вне NVS, две финальные копии на
разных NVMe проверены. Владелец подтвердил экран, касания и Wi-Fi.

Полный стенд 942.657 с / 1800 с, одна запись хоста (выбор `.3` через
8 КиБ otadata), full restore 0. Повторный INSTALL: 798 проверок/error0;
Общий SESSION local minimum 96967 байт (прерванная запись);
успешный retry — 98375 байт,
остаток стека ≥7072/12288, touch age ≤19 мс — не физическая задержка.
Промежуточный неполный образ/otadata не считаны; отсутствие ранней активации
выведено из native admission gate, итоговый полный образ/VALID считаны независимо.

Первый сеанс остановлен на раннем переподключении и восстановил bench.4;
причина не установлена, его FAIL сохранён. Без OTA кнопка удержала сеть
отключённой более 85 с; повторный полный стенд прошёл без ослабления guard.
[274 host / 274 sanitizers / 24 проверки процедуры](evidence/build/esp32-ota-wifi-retry/README.md)
PASS; 56 частичных сбоев теперь также проверяют полный retry в том же процессе.
Firmware/assets/context прежние; UI fix «Обновление отменено» ещё не на плате.

Это добровольное отключение STA, не исчезновение RF/AP. Далее P1: независимая
потеря Wi-Fi/питания, production policy/budget/version discovery; P2 — чистая
воспроизводимость. Runtime 5.3.2/FPS/physical latency ещё не измерены. Контексты
только до 25 ноября 2026, 08:00 Asia/Almaty; новые release/tag — отдельное
точное разрешение, self-merge запрещён. F407 ee7d179/CAN/motion/eFuse/option
bytes не затронуты. Закрытые пакеты не переиспользовать; ниже история.

## История: native pending confirmation/refusal/rollback a74bfcd — PASS

[Реальный USB boot стенд](evidence/hardware/2026-11-24-esp32-native-boot-a74bfcd/README.md)
закрыт за1031,352s/1800s: fresh16MiB/device MD5/SHA/two-NVMe → configured
factory-control PASS → ota_0 NEW/VALID → unprovisioned ota_1 NEW/INVALID/native
rollback в healthy ota_0 → полные исходные factory2MiB/otadata8KiB/два OTA slots
по3MiB/verify/UART30 PASS. Native4KiB otadata writes ожидаемы; bootloader/table
не записаны.9 обычных write calls/4 captures/full recovery0; на ESP32 fecc05d.

Exact source a74bfcd, открытый PR81, оба pinned SDK/4 ELF и source CI30/main15,
265 host/265 sanitizers/analyzer PASS до USB. Hardware только6.1.1. Это прямой
USB fixture, не signed network INSTALL или SemVer upgrade. Published bench.2
не использовался и остаётся read-only. Physical UI/FPS/latency ночью не наблюдались.
Далее отдельный gate install_reviewed для CHECK-only context и настоящий
configured signed installable payload/HTTPS INSTALL/resource check. Production
budget, потеря Wi-Fi/питания и app Flash writes при активном RGB ещё не приняты.

## История: a29c9ed — полный signed CHECK и три reset-повтора PASS

[Полный подписанный CHECK](evidence/hardware/2026-11-24-esp32-signed-check-a29c9ed/README.md)
на ESP-IDF6.1.1 закрыт за1095,492s: свежие16MiB/device MD5/SHA/two-NVMe,
configured control PASS → ровно один автоматический CHECK → весь factory2MiB
fecc05d/verify/preservation/UART30 PASS. IMAGE_VERIFIED(7), все ошибки0,
406 resource checks; полный payload bench.2 проверен без Flash sink/INSTALL.
SESSION local minimum internal97399bytes, сетевой largest63488, остаток стека
6896/12288bytes; touch age0–20ms/errors0. Cleanup/окна/CA/hostname/date/timeouts
и прежние floors сохранены. Physical UI/FPS/latency ночью не наблюдались.

[Software evidence](evidence/build/esp32-ota-zero-length-check/README.md):237
host/237 ASan/UBSan/LSan, actual-source analyzer, четыре configured ELF/BIN
ESP-IDF6.1.1/5.3.2 PASS. Source a29c9ed CI30/30 и mainc3b82f0 CI15/15 прошли
до стенда. Runtime5.3.2 не испытывался. PR #80 открыт, самостоятельно не сливать.

[Повторяемость](evidence/hardware/2026-11-24-esp32-signed-check-repeat-a29c9ed/README.md)
также PASS: новый свежий снимок/two-NVMe, контроль90s, три reset CHECK без
повторной записи auto-app, весь factory fecc05d/verify/preservation/UART30.
Сеанс закрыт за1148,571s;3×IMAGE_VERIFIED/error0/406checks, SESSION local minima
internal97783–99427bytes, largest63488, stack6896/12288, touch1–18ms/errors0.

Далее отдельный [PR #81](https://github.com/avlyubimov/TV4-CNC/pull/81): рабочий
local context до pending confirmation и native boot/rollback проверка. Затем
configured installable payload и сетевой INSTALL. Опубликованный unprovisioned
bench.2 остаётся только read-only: его нельзя устанавливать или менять assets/tag.
Production resource budget, INSTALL и испытания потери питания не приняты.

[SWD readback F407](evidence/hardware/2026-11-24-f407-readback/README.md) PASS:
current1MiB/ee7d179 exact bytes, self-tests/guards/progress/resume; без прошивки,
reset и RAM test requests. Две приватные current copies на разных NVMe проверены.
Владелец разрешил автономные обратимые проверки изолированных плат до24ноября
08:00 Asia/Almaty: каждый сеанс≤1800s и recovery reserve до срока; без eFuse,
option bytes/CAN/motion/merge/новых релизов. Ключи/context/бэкапы вне Git/CI.

## История: b01ff48 контроль PASS, CHECK остановлен на нулевой длине HTTP302

[Один автономный CHECK](evidence/hardware/2026-11-24-esp32-signed-check-b01ff48/README.md)
закрыт: control PASS; auto attempted1/pass0, HTTP302/header bytes5704/bad_headers1.
Resource guard0/checks2/stack6896 — ещё не full session budget. Весь factory
fecc05d возвращён/verify/UART30 PASS, full restore0; owner UI ночью не наблюдался.
[SWD readback F407](evidence/hardware/2026-11-24-f407-readback/README.md) PASS:
current1MiB/ee7d179 exact bytes, self-tests/guards/progress, resume; без прошивки/
reset/RAM test requests. Две приватные current copies на разных NVMe проверены.

[Следующий exact пакет](plans/P1_AUTONOMOUS_SIGNED_CHECK.md) исправляет
семантику ESP-IDF5/6: fetch_headers выставляет is_chunked для Content-Length0,
даже без Transfer-Encoding. Narrow adaptation только для explicit zero length
без TE; empty200, unknown framing, CL+TE, duplicates/compression и прочие
contradictions отвергаются. Сначала237 host/sanitizers/оба SDK/CI, затем новый
fresh16MiB/two-NVMe → control flag0 PASS → один full CHECK flag1 → весь fecc05d.
Стенд b01ff48 закрыт, не повторять. Подпись/full stream/install/rollback ещё не
приняты. Пороги/CA/hostname/date/timeouts и обычные профили сохраняются.

Действует разрешение владельца на автономные обратимые проверки изолированных
плат до24ноября08:00 Asia/Almaty: finite≤1800s/recovery reserve, без eFuse/
option bytes/CAN/motion/merge/новых релизов. Published bench.2 остаётся read-only.

## После PR #77: опубликованный payload и следующий configured CHECK

[Prerelease v0.1.0-bench.2](https://github.com/avlyubimov/TV4-CNC/releases/tag/v0.1.0-bench.2)
опубликован по отдельному разрешению на c013ddf:11 downloaded assets/SHA,
подпись и полный BIN Python+C PASS; CI source30/main15/tag15 PASS.
[Протокол публикации](evidence/build/ota-signed-check/publication.md).
[Первый configured стенд](evidence/hardware/2026-11-23-esp32-signed-check-c013ddf/README.md)
закрыт: boot/touch PASS, два ранних owner CHECK во время контроля дали
SESSION_RESOURCE/stack3024 ниже floor3072. Planned CHECK420s не запускался;
factory fecc05d возвращён/verify/UART/owner PASS, full restore0.

Следующий результат — [configured worker headroom](plans/P1_CONFIGURED_WORKER_HEADROOM.md):
12288 вместо8192 только при provisioned context; ordinary3072 и bench8192
прежние. Floors/CA/time/touch не снижать. Новый exact BASE после двух SDK/CI:
чистый контроль, один CHECK по команде, возврат. Время проверки явно продлено
владельцем; finite1800s и recovery reserve сохраняются. SESSION4/production
budget/install/confirmation/rollback ещё не приняты; F407/CAN/motion не менялись.


## 23 ноября: LVGL PSRAM и HTTPS — PASS, далее signed CHECK

PR #75 слит владельцем, main1682da0 CI15/15 PASS. [Стенд38f70b9](evidence/hardware/2026-11-23-esp32-lvgl-38f70b9/README.md)
завершён за1063,692s: fresh16MiB/device MD5/SHA/two-NVMe, baseline46cf400 →
новый control → три TLS reset boots → весь factory2MiB fecc05d/verify/UART30 PASS.
Четыре writes/шесть captures; full restore не понадобился. На плате fecc05d,
F407 ee7d179 не открывался. Владелец заранее разрешил необходимые P1 стенды
23ноября2026 Asia/Almaty без повторных вопросов; этот exact пакет уже закрыт.

Свободная internal RAM control16771–16831 →124703–124755bytes, largest7680→63488.
Три verified HEAD HTTP200, cleanup1, полные DMA traces без allocation failures;
TLS local minimum108563–108867, remaining stack3760–3904/8192, touch2–19ms/errors0.
Возврат fecc05d touch1–11ms PASS. Это UART evidence, не physical touch/FPS:
render/event samples0, визуального owner подтверждения сегодня нет.

[Software evidence](evidence/build/esp32-lvgl-psram/README.md):16 clean ELF/BIN
двух SDK,183 host/183 sanitizer tests, actual allocator analyzer/ELF/config PASS.
Global malloc policy/stack/DMA64KiB/TLS16384/4096/RGB/pins/clocks/touch/CA/time
не ослаблены. [Следующий этап](plans/P1_SIGNED_SESSION_RESOURCE.md) — настоящая
signed CHECK/session4 с полным manifest/image stream в существующем worker8192,
затем install/confirm/rollback и manual release acceptance. Локальный ключ уже создан; стендовые SemVer/метки согласованы.
Начальная time/resource policy для CHECK23ноября одобрена владельцем;
exact candidate теперь опубликован отдельно, см. актуальный раздел выше;
SETUP/CHECK/INSTALL gates сохраняются, test keys/floors из HEAD не назначать.

## История до стенда38f70b9

## 23 ноября: DMA shortage, полный snapshot restore проверен

[Стенд46cf400](evidence/hardware/2026-11-23-esp32-dma-46cf400/README.md):
control PASS1–20ms, SNTP PASS, TLS handshake FAIL (ESP32794/Mbed32640),
9 failed allocations из DMA|INTERNAL|8BIT,4 retained/5 lost. Headers не читались;
точный failed request AES неизвестен. Плата возвращена на fecc05d: factory
verify PASS, после старого UINT32_MAX touch race выполнен один full fresh16MiB
restore/verify/reset PASS. Отдельный UART30s после него PASS3–19ms. Owner
visual/touch check сегодня не получен; основной810,754s и дополнительный30s
сеансы закрыты. eFuse/F407/CAN/motion не затрагивались. Действует заранее
данное разрешение23ноября; использованный пакет повторять нельзя.

Следующий P1 — официальный LVGL PSRAM heap только OTA: dashboard использовал
100516bytes internal без расхода PSRAM. Это направление устранения дефицита,
пока не hardware-qualified fix. Signed CHECK/install/rollback остаются открыты.

## История до 23 ноября

## 22 ноября,23:25–23:37: touch PASS, AES allocation в HTTPS

[Новый стенд3927063](evidence/hardware/2026-11-22-esp32-worker-tls-3927063/README.md) завершён за743,183s:
fresh16MiB/MD5/SHA/two-NVMe PASS; control touch_fresh16/16, age2–19ms/errors0.
SNTP PASS; первый HEAD FAIL после `esp-aes: Failed to allocate memory`, TLS132/
status-1/cleanup1. Остальные TLS boots остановлены. Три writes/три captures,
весь factory2MiB fecc05d возвращён/verify/UART/owner UI-touch-Wi-Fi-SETUP PASS.
Владелец подтвердил и временный3927063. F407 ee7d179 не открывался; full restore
не понадобился, сеанс/разрешение закрыты. [Следующая работа](plans/P1_AES_DMA_MEMORY.md)
— измерить request/caps/DMA fragmentation и устранить дефицит без отключения
AES/CA/time или уменьшения TLS/DMA/display параметров. Signed OTA ещё не принят.

## История прежних стендов

## 22 ноября: контроль a5f8b7e остановлен, fecc05d возвращён

[Стенд](evidence/hardware/2026-11-22-esp32-worker-tls-control/README.md) завершён
за608.667s: fresh16MiB/device MD5/SHA-256/two-NVMe PASS, control8192 app-only
write/verify/UART90.101s. Одно touch_age_ms=4294967295 на uptime26335ms из16
samples при touch_errors0; остальные0–19ms. touch_fresh FAIL сохранён,
TLS image не записывался, SNTP/HEAD не запускались. Весь factory2MiB fecc05d
возвращён из свежего снимка/verify/UART30.046s/owner HMI-touch-Wi-Fi-SETUP PASS.
Две writes/два captures, полный16MiB restore не понадобился. На ESP32 fecc05d,
F407 ee7d179 не открывался; разрешение использовано, новых аппаратных действий нет.

В actual app_main найдены два clock-before-snapshot paths. Host injections
воспроизводят underflow/false-health, исправление копирует snapshot прежде clock.
Пороги100/500ms, polling20ms и строгий hardware parser сохраняются. Исправление
ещё не испытывалось на плате; TLS/crypto/install/floors/rollback остаются открыты.

## 22 ноября,20:37: контроль3072/worker8192 и возврат fecc05d

База main `dfa9f28`, PR #1–67 слиты. [Стенд3072/8192](evidence/hardware/2026-11-22-esp32-worker-stack/README.md)
завершён22ноября за928.998s по отдельному разрешению: fresh16MiB/device MD5/
SHA-256/two-NVMe, контроль3072 и три reset-запуска8192, три app/factory writes,
пять UART captures и возврат всего factory2MiB fecc05d/verify PASS.
Владелец подтвердил HMI/касания/Wi-Fi/OTA SETUP временного8192 и возвращённого
fecc05d. На ESP32 fecc05d/factory/tv4-16m-ab-v1; F407 ee7d179 не открывался.
Полный16MiB restore не понадобился; сеанс и разрешение закрыты.

Worker8192 watermark6608–6784bytes, BOOT local15767–15863; periodic internal
free14291–16863/largest7680 против control21795–21799/largest12288 после IP event.
Первый8192 включал UI-проверку: нагрузка различалась. Это unprovisioned reset
boot evidence, не configured TLS/install/production floor или cold-power/soak.
Ключ/context не заданы, CHECK/INSTALL закрыты. FPS/latency/slot confirm/rollback/
power-loss/full recovery не приняты. Новых hardware разрешений нет.

Ниже сохранены результаты предыдущих завершённых сеансов.

## 22 ноября, 18:21: замер нового старта и возврат fecc05d

База mainb5f4b38, PR #1–64 слиты. [Стенд нового порядка старта](evidence/hardware/2026-11-22-esp32-startup-order/README.md) завершён
по отдельному разрешению за609.074s: fresh16MiB/device MD5/SHA-256/two-NVMe,
app-only diagnostic b5f4b38/verify/capture90.173s, factory2MiB fecc05d return/
verify/capture30.048s PASS. Владелец подтвердил экран/касания/Wi-Fi/OTA SETUP на b5f4b38 и после возврата fecc05d.
На ESP32 fecc05d/factory/tv4-16m-ab-v1, F407 ee7d179 не открывался.
Полный16MiB restore не понадобился; разрешение использовано, новых операций нет.

BOOT local minimum20715 против1887 в fc90200, history7796 после stop;
periodic free21575..21751/largest12288, PSRAM6090108, OTA-worker1664из3072.
Это один instrumented run, per-heap minima не simultaneous free/OOM/floor.
Largest вырос, steady free немного меньше. Тот же returned fecc05d дал history6956
вместо прежнего112: повторяемость и нагрузка ещё требуют проверки.
Configured8192/TLS/install/key/context/floors остаются открытыми, CHECK/INSTALL
без настройки закрыты. FPS/latency/soak/slot confirm/rollback/power-loss не приняты.

Исторические разделы ниже относятся к завершённым прежним сеансам.

## 22 ноября, 16:44: фазный BOOT стенд, fecc05d возвращён

Отдельный разрешённый fc90200/rev12-ota/SDK6.1.1/diagnostics1 завершён за
608.700s. Fresh16MiB snapshot MD5/SHA-256 и две private NVMe-копии PASS.
SHA-256: d84fe13900806d9646e1e2edb8df0c4fe897aa6de85f14c28bfd0624f101ff46.
App-only write/verify/MD5 вне factory, capture90.103s, возврат всего factory2MiB
fecc05d/verify/capture30.051s PASS; bootloader/table/otadata сохранены.
Owner подтвердил экран/касания/saved Wi-Fi/OTA SETUP. [Полный отчёт](evidence/hardware/2026-11-22-esp32-ota-memory/README.md).

7startup points и BOOT window: APP_ENTRY history202308, local minimum1887
к UI_READY, после stop history112. Конкретная transient allocation не найдена;
SDK per-heap сумма не simultaneous free/OOM или разрешённый floor.
16samples: internal free22279..22343/largest7680, PSRAM6090124,
OTA-worker остаток1488bytes из3072; configured8192/TLS/install не испытывались.
Factory self-test marker PASS; полный16MiB restore/slot confirmation/rollback/
power-loss/FPS/latency/soak не испытаны. Factory-partition restore проверен.
На плате fecc05d/factory/прежняя A/B-карта; F407 ee7d179 не открывался.
Сеанс закрыт, новых устройств/reset/Flash после него нет. История ниже относится
к более ранним этапам, включая прежнее отсутствие post-migration snapshot.

## 22 ноября, 14:05: ESP32 переведён на factory + A/B

Отдельно разрешённая USB migration fecc05d/rev12-ota/ESP-IDF6.1.1 завершена за
117,810s. Четыре записи/MD5/readback PASS; NVS/PHY до app boot побайтно сохранены.
Действующая карта теперь tv4-16m-ab-v1: factory2MiB + два OTA slots3MiB.
Загрузился factory fecc05d; PSRAM8MiB, instructions/rodata XiP, SDK memory test,
RGB/GT911/LVGL ready подтверждены UART. Один capture89,114s, без panic/reboot loop.
Владелец подтвердил экран/касания/saved Wi-Fi и OTA SETUP с недоступными
проверкой/установкой. Ключ/context отсутствуют. [Подробный отчёт](evidence/hardware/2026-11-22-esp32-ota-migration/README.md).

16 periodic samples: internal free22851–22907/largest7680/history112bytes;
PSRAM free6090732bytes. History112 требует разбора по фазам; это SDK сумма
per-heap minima, не simultaneous peak/OOM или production floor. Render/event
samples0 не позволяют судить о FPS/latency; OTA-worker stack не измерен.
Configured install/slot confirm/rollback/network/power loss/recovery/soak ещё
не проверены. Условный restore не выполнялся; обе private16MiB NVMe копии
снимка8f0d899 и original factory backup сохранены. Новый полный snapshot не делался.

На ESP32 оставлен fecc05d factory. F407 ee7d179 не открывался; eFuse/STM32/CAN/
motion не затронуты. Сеанс завершён, после него новых UART/reset/Flash операций нет.
История ниже описывает состояние до миграции, не текущую установленную firmware.

## 22 ноября, 13:28: резервный снимок ESP32 перед OTA

По отдельному разрешению выполнены read-only preflight, полный snapshot16МиБ,
проверка соответствия всей Flash по MD5, SHA-256 и приватные копии на двух
физически разных NVMe. Security flags0, Secure Boot/Flash Encryption отключены;
eFuse/Flash program/erase не выполнялись. [Результаты и пределы](evidence/hardware/2026-11-22-esp32-pre-ota-snapshot/README.md).
Действующая карта NVS/PHY/factory2MiB и app descriptor8f0d899/ESP-IDF6.1.1
проверены по локальному снимку. После reset владелец подтвердил прежний HMI,
касания и Wi-Fi. Разрешённый12-минутный сеанс завершён, новые операции им не разрешены.

Новый rev12-ota не записан; PSRAM XiP boot, USB migration/recovery, signed OTA,
rollback/power-loss и runtime margins остаются открытыми. На F407 по-прежнему
ee7d179; к нему, CAN и приводам в этом сеансе не обращались. Подготовленный
clean-main fecc05d bundle — будущий образ, не installed firmware.


## 22 ноября, 11:33: успешный базовый стенд F407

22 ноября 2026, база main `07fb406e37ebd1f1e019dbee0b54e8bb5571be1a`, PR #1–57 слиты.
После отдельного разрешения один стенд ee7d179 завершён за16,196s, exit0:
program/verify/exact identity, RUNNING, data/BSS/один CCM word/guards, progress,
watchdog reset и UsageFault capture/reset **PASS**. На F407 оставлен работающим
clean `ee7d179435f3f9e7598c7646b85ff64f4d5e9a32`, BIN2540bytes. Условный restore
не понадобился. Предыдущий c09 FAIL8 и проверенный полный snapshot restore — история.

Плата изолирована, только питание/SWD; option bytes/OTP/CAN/motion/ESP32 не менялись.
Этот разрешённый сеанс завершён. Полный RAM/CCM stress, stack high-water,
точные HSI/LSI/HSE частоты, physical GPIO/CAN/inhibit и power-loss остаются открытыми.
P0 выполнен на базовом стенде; следующий приоритет — P1 ESP32 OTA с existing
HTTPS/crypto и review16MiB factory+двух OTA slots/USB migration. Новых hardware
операций или будущих CAN loader addresses это не разрешает.

[Успешный стенд ee7d179](evidence/hardware/2026-11-22-f407-ee7d179-bench/README.md), [пять snapshots](evidence/hardware/2026-11-22-f407-ee7d179-bench/snapshots.md).
Ticks1499→2997 и heartbeat/feed14→29 при boot1; watchdog request дал boot2,
UsageFault request — boot3/CFSR.UNDEFINSTR/валидный frame/PC0x0800044c в точном
ELF. После fault ticks3005→4501, heartbeat/feed30→45, boot3 неизменен. Пять
warm-history CRC проверены локально. Это минимальный init/probe, не full RAM test.
Probe sample3.255666V не является calibrated/load measurement; nominal HSI16MHz
не измеряет частоту. NRST не подключён; новый manual RESET не понадобился.
Backup2×1MiB и independent NVMe copy сохранены, новые full-Flash reads не делались.
ESP32 ordinary8f0d899 прежний. Остальные аппаратные blockers ниже сохраняются.

## История до 11:33: c09 отказал, snapshot восстановлен

22 ноября 2026, main `4fe84f10a70228b9f440f41c6ccc50869919042a`, PR #1–56 слиты.
Первый реальный c09a20e был записан и verify прошёл, но boot bench завершился
**FAULT/error8 (IWDG_TIMEOUT)**. После восстановления SWD с DBG_SLEEP полный
проверенный снимок1MiB записан обратно, verify/reset-run успешны.
**На завершение прежнего сеанса был восстановлен snapshot, не c09a20e.** Все пять аппаратных сеансов завершены.
Надпись STM32F407VGT6 сверена владельцем; Flash1024KiB/driver12sectors/RDP0/
nWRP0xFFF прочитаны. Current backup2×1MiB и SHA-проверенная копия на другом
физическом NVMe сохранены приватно. NRST к ST-Link не подключён; RESET отпущен.

Исправлены IWDG start-before-sync и DBG_SLEEP в OpenOCD, обновлены
регрессионные тесты и runbook. Новый ELF/BIN программно проверен; его работу
на плате ещё не подтверждали. После CI/review потребуется **новое разрешение
на точный образ и стендовые действия**. Watchdog/UsageFault/CCM/guards/progress
пока не прошли; нет GPIO/CAN/motion, option-byte/OTP или изменений ESP32.

[аппаратные факты и логи](evidence/hardware/2026-11-22-f407-swd-preflight/README.md). В recovery прочитаны state5/error8, watchdog_started0,
ticks/heartbeat/feed0, history previous_reason8. Эти нули означают, что boot
self-tests не достигнуты; они не доказывают дефект SRAM/CCM. Debug CR0→1 и
доступ после ручного RESET зафиксированы. Полное восстановление1MiB имеет
Verified OK и marker VERIFIED_SNAPSHOT_RESTORED, общий bench exit1 сохранён.
Probe samples3.257257/3.260437V — не calibrated/load test. REV_ID0x101f означает
silicon5 или6 по ST, exact revision ещё неизвестен; core r0p1 — другое поле.
Snapshot проверен как текущее ПО до стенда, его original factory identity не доказана.
HSE/точность HSI-LSI, полные RAM/CCM/stack stress, pinout/GPIO/CAN/inhibit остаются
неподтверждёнными. Ни один сеанс не менял option bytes/OTP/CAN/motion.

## Исторический программный snapshot P0 (до разрешённого SWD preflight)

22 ноября 2026, от main610f174 (PR #55 слит). Подготовлен настоящий
[STM32F407VG HSI bench](STM32_FIRST_IMAGE.md): ELF/BIN/map, официальный
Flash1MiB/SRAM112+16KiB/CCM64KiB/12sectors/98vectors contract, watchdog и
RAM/SWD diagnostics. Это программная подготовка, **не исполнение на плате**.
SWD/serial/USB/read/reset/Flash/backup действия не выполнялись.
Суффикс VGT6 и owner facts ниже прежние; full physical marking/package,
реальные HSI/LSI/HSE/RAM/CCM/reset/watchdog/protection/erase/restore/GPIO/CAN
не подтверждены. Официальные адреса теперь рассмотрены и не являются unknown
для software bench profile; это не подтверждает экземпляр или CAN loader layout.
Перед первой записью — [отдельное разрешение и runbook](STM32_STLINK_RUNBOOK.md),
original F407 backup SHA/независимая копия/protection preflight. Установленный
ESP32 ordinary8f0d899 не менялся. Всё ниже — факты владельца и история этапов.


PR-07v от main `5e76626`: [threaded signed HOST tests](STM32_THREADED_LINK.md)
добавляют программную проверку отдельного driver actor, не аппаратное испытание.
Owner SWD/core/Flash1024KiB/3,252V/backup/vector facts ниже прежние; новых
подключений/SWD/UART/reset/Flash/backup reads не было. ESP32 ordinary8f0d899.
Full marking/package/RAM/CCM/HSE/IRQ/erase/protection/GPIO/CAN/restore остаются
неподтверждёнными; software ACK и join не доказывают physical drain/inhibit.

Слитый PR #53, PR-07u от main `bc35a37`: [подтверждённая пауза приёма](STM32_INGRESS_OWNER.md) связывает actual
ingress и channel RX. Смена фазы ждёт exact driver ACK и actual pending/staged/
ring/RX drain; resume выдаёт новую epoch без сброса clocks/counters/IDs.
Только lower fragment timeout восстанавливается после ACK+cleanup; sticky faults
и original upper deadlines сохраняются. Software barrier не peripheral/IRQ/DMA/
remote drain. Target port/identity/resources/runtime/install/hardware gates открыты.

Слитый PR #52, PR-07t от main `25e635c`: [очередь входящих кадров](STM32_FRAME_INGRESS.md) добавляет bounded owned
SPSC capture/stage/fresh-check, сохранение original capture time при full/retry
и sticky clock/expiry/overrun/exhaustion. Host71/sanitizers71/standalone45/TSan6
PASS. ARM1060text/data0/bss0/frame48 отдельно, прежние budgets/SDK pins сохранены.
FRAME не verified; empty не producer-stop/phase-cutover. Реальные target port/
clock/backend/identity/runtime/installer и hardware gates открыты. Устройств не касались.

Слитый PR #51, PR-07s от main `db50840`: [owned driver dispatch](STM32_DRIVER_DISPATCH.md) связывает actual
claimed frame, bounded publication/take/fresh check и correlated return. Untaken/
taken jobs и первый pending report сохраняются при cancel/timeout/full. Host68/
sanitizers68/standalone42/TSan4 PASS. Software revocation не physical inhibit;
target ISR/RTOS/cache/DMA/clock/backend и аппаратные gates открыты. Устройств не касались.

Слитый PR #50, PR-07r от main `2c6fd1c`: [SPSC completion mailbox](STM32_COMPLETION_MAILBOX.md) добавляет bounded
атомарную передачу owned reports от одного producer к одному consumer и actual
bound owner. Host65/sanitizers65/standalone39, ThreadSanitizer2/2 PASS. Это C11
software contract; target ISR/RTOS/cache/DMA/driver truth и аппаратные gates ещё
не подтверждены. Аппаратных операций не выполняли.

Слитый PR #49, PR-07q от main `efa2727`: [очередь событий завершения](STM32_DRIVER_EVENTS.md) связывает actual
egress и owned event FIFO. Full означает backpressure/retry; current-time service
обрабатывает максимум1 event, не продлевает deadlines. Host61/sanitizers61/
standalone35 PASS. Это serialized software API; реальные ISR/RTOS/driver/reset,
identity/runtime/install и аппаратные gates остаются открытыми. Аппаратных операций не выполняли.

Слитый PR #48, PR-07p от main `555007d`: [bound TX egress/driver tickets](STM32_UPDATE_EGRESS.md)
добавляет bounded frame ledger и owned channel TX. Phase advance ждёт actual
correlated local driver returns; timeout/uncertain сохраняют held claim. Host59/
sanitizers59/standalone33 и independent signed chains проходят. Это local
ownership contract, не real driver/remote ACK/auth/physical/install proof.
Hardware facts/blocks прежние; устройств нет, Flash/pins не назначены.

PR-07o от main `389de77`: [shared update channel](STM32_UPDATE_CHANNEL.md)
объединяет TU/MS в одном bounded software link с retained counters, owned frame
queue и local phase/role filters. Host56/sanitizers56/standalone30 и independent
signed chains проходят; original image windows/verifier/lease/model/close прежние.
Local queue empty не remote delivery/flush/auth/install proof. Runtime/driver/
identity/resources и все hardware blockers остаются открытыми; устройств нет.

PR-07n от main `d18cf93`: [metadata setup/shared namespace](STM32_METADATA_SETUP.md)
связывает original CLOSED image negotiation, live empty image endpoints и
metadata DATA. Paired ID выделяется из общего volatile pool, raw MS exchange
проверен с потерями всех фаз, complete metadata endpoints закрывают pool.
Host54/sanitizers54/standalone28, independent verifier/lease/model/close прежние.
Это software local contract; authentication/persistent identity/runtime/installer
и все physical F407 blockers открыты. Устройств не касались.

PR-07m [metadata transport](STM32_METADATA_TRANSPORT.md) — software host/ARM
foundation, не новый аппаратный результат. RX1728/snapshot1212 host bytes и
отдельный archive1568text не подтверждают F407 RAM/clock/CAN/bootloader reserve.
Owner facts/ordinary8f0d899 прежние; никаких device/SWD/UART/reset/Flash/backup reads.

PR-07l [one-clock host composition](STM32_UPDATE_TIMING.md) не добавляет
аппаратных фактов. Synthetic delays/2551ms не measured CAN/CPU/latency или
подтверждённый timing/RAM reserve. Owner facts/ordinary8f0d899 и blockers ниже
сохранены; никаких новых устройств/SWD/UART/reset/Flash/backup rereads.

PR-07k [fragment/reassembly](STM32_UPDATE_FRAGMENTS.md) — только host/ARM compile,
без новых аппаратных фактов. Local route/generation не actual CAN mapping,
identity/authentication или физический safe state. Owner SWD/core/Flash/backup
facts ниже сохранены; ordinary8f0d899 прежний. Устройства/backup не читались.

PR-07j [byte codec](STM32_UPDATE_WIRE.md) проверен на host/ARM compile и signed
RAM chains; это не физический CAN/link/identity/память или новый boot платы.
Никаких SWD/UART/reset/Flash/backup rereads. Owner facts и ordinary8f0d899 прежние.

PR-05d [build binding audit](RELEASE_BUILD_BINDING.md) — только host tooling,
не новые измерения. Unsigned build pin/full bytes/signature consistency не
подтверждают actual layout, F407 RAM/HSE/Flash geometry/GPIO/CAN или recovery.
Factory/A-B/profile mismatch остаются blockers; устройства/backup не читались.

Актуализация20ноября2026: владелец повторил только суффикс VGT6, новых аппаратных
измерений нет. Остальной снимок на19ноября2026. Источники: сообщения/фотографии/терминальные журналы
владельца и проверенные файлы репозитория. В PR-01 агент не подключался
к устройствам и не повторял аппаратные проверки. «Сообщено владельцем» не
равно независимому измерению агентом. Новые результаты добавлять с версией
ПО, способом проверки, датой и ограничениями; исходные дампы не публиковать.

## Наличие и подтверждения

| Узел | Подтверждено / источник | Что не подтверждено |
|---|---|---|
| ESP32 HMI | Waveshare ESP32-S3-Touch-LCD-7 PCB Rev 1.2, 800×480; владелец и фото | Длительный stress/thermal test, стабильность всех подсистем |
| Flash ESP32 | Приняты 16 МБ; полный локальный образ 16 777 216 байт, SHA-256 проверен; [backup](BACKUP_STATUS.md) | Успешное восстановление заводского образа, отдельная копия вне основного диска |
| PSRAM ESP32 | ROM/esptool сообщает Embedded PSRAM 8MB AP_3v3; rev12 требует octal 80 МГц | На b93cf3b агент подтвердил startup PSRAM 8MB/pool 8192K и свободную память; полный runtime memtest/stress и пропускная способность не проверены |
| Запись HMI | 19 ноября после headroom test возвращён ordinary rev12 8f0d899, 3/3 hashes verified; владелец подтвердил HMI/touch/Wi-Fi; отчёт ниже | Boot ordinary не перечитывали по UART; физические FPS/latency/soak не измерены |
| RGB LCD | На фото владельца HMI и список Wi-Fi выводятся на физический экран | Измерения tearing, FPS/scanout, ориентация/качество всех областей |
| GT911 | На b93cf3b владелец подтвердил касания, удобную клавиатуру и показ/скрытие пароля | Покрытие углов, multitouch/ошибки, latency, воспроизводимый полный тест сенсора |
| Wi-Fi | Физический список SSID/RSSI виден на фото; владелец сообщил ошибку 263 | На b93cf3b владелец подтвердил подключение/IP, агент видел wifi_ip_events=1 в обоих запусках. Неверный пароль, полный reconnect/NVS power-cycle stress ещё не проверены |
| Защита ESP32 | По переданному get-security-info Secure Boot и Flash Encryption Disabled | Это не разрешение менять eFuse; не утверждается защита от физического чтения паролей |
| F407 | STM32F407VGT6 marking owner; core/ID/Flash1024KiB/driver12sectors/RDP0/nWRP0xFFF прочитаны; ee7d179 program/verify, базовый boot/CCM/guards/progress/watchdog reset/UsageFault PASS22ноября | Полные RAM/CCM stress/high-water, HSE/точные частоты, pinout/GPIO/CAN/inhibit и power-loss recovery неизвестны |
| Backup F407 | Current snapshot2×1048576bytes byte/SHA/basic vectors PASS, independent NVMe copy SHA PASS; в прежнем failed-c09 сеансе snapshot restore/verify/reset PASS. В успешном ee7d179 restore не понадобился | Factory provenance snapshot не доказана; power-loss recovery не испытан; dumps/их SHA/private paths не публикуются |
| USB F407 | Владелец сообщил 0483:5720 Mass Storage Device | Принадлежность именно F407 плате нужна отдельная проверка; VID/PID не определяет part number/память/bootloader |
| ST-Link V2 | По отчёту владельца работает с Blue Pill и с конкретной F407 по SWD | Версии probe/debugger для нового F407 сеанса и испытание restore не сообщены; доступ не разрешает новые device operations |
| Blue Pill | STM32F103C8T6; OpenOCD 0.12.0 видит Cortex-M3, Flash 64 КиБ, SWD работает; отчёт владельца | CAN, таймеры, bootloader, подключение к станку не испытаны |
| Backup Blue Pill | Сохранён локально, таблица векторов структурно проверена; отчёт владельца | Путь/хеш в публичном Git не фиксируются без отдельной безопасной записи отчёта; восстановление не проверено |
| Ось X/Z | Владелец проверил вращение в обоих направлениях на автономном NEMA23 с CL57 | Подача реальных осей, механика, ток и удержание под нагрузкой, аппаратный останов |
| CAN | Heartbeat из Flash, в том числе запуск пары CL57 с панелью `b54cfb7` | Терминация, сигнал, bus-off и замер времени до физической остановки при разрыве шины |
| microSD | Каталог карты 8 ГБ открывается по сообщению владельца. Тестовый файл сверён утилитой в RAM | Длительные испытания, извлечение, замена карты и проверка новых экранов касанием |
| OTA / motion | Read-only verification/session PR #9–13 слиты; installer/реальный motion отсутствуют | ESP32 A/B, STM32 bootloader, CAN update, реальные оси/шпиндель не испытывались |

Актуальное сообщение о заказанном, но не полученном двигателе заменяет старое
неоднозначное «purchased/test drive». Старое имя STM32F407VGT6 не считать
аппаратным измерением. В новом сообщении для PR-02 владелец подтвердил
суффикс VGT6; источник — сообщение, не SWD чтение агента. Новый owner SWD report
ниже подтверждает доступ/core/Flash, но не физическую маркировку корпуса.
Ответ20ноября «vgt6» повторяет этот суффикс; полное обозначение и маркировка
HSE не переданы. Новые SWD/clock/GPIO/CAN или backup операции не выполнялись.

PR-08a [локальные сведения о ПО](FIRMWARE_INFO_UI.md) проверены только host/SDK
builds; на устройство этот UI не записывался. «Локальные данные HMI» означает
app descriptor, не новую аппаратную проверку. На стенде прежний ordinary8f0d899;
версии STM32/CAN остаются неизвестными, hardware gates не закрыты.

PR-07f [logical negotiation](STM32_UPDATE_NEGOTIATION.md) — только RAM/ARM compile
и signed integration. Test boot epochs/pool counters не являются измеренными
device identity или persistent recovery. Новых подключений/прошивки/измерений нет.

PR-07g [independent release binding](STM32_RELEASE_BINDING.md) — host/ARM software
проверка signed document/образа. Local policy и RAM budgets не подтверждают MCU
context, memory/erase map или readiness. Новых hardware действий нет; ordinary8f0d899
и owner facts ниже сохраняются.

PR-07h [release handoff](STM32_RELEASE_HANDOFF.md) — software integration нового
signed document с live lease/RX/context/vector guards и historical completion.
Host/sanitizer/ARM checks не подтверждают реальную память/Flash/GPIO/CAN или
physical quiescent state. Новых измерений/подключений нет, аппаратные факты прежние.

PR-07i [RAM staging source](STM32_STAGING_SOURCE.md) — host/ARM software
consumer/lease backend. Explicit caller buffer не резервирует RAM/Flash и не
доказывает, что image1024KiB помещается в F407 RAM. Production medium/budget и
durable recovery не выбраны; новых hardware действий или подтверждений нет.

PR-05c [offline cohort review](RELEASE_COHORT_REVIEW.md) добавляет host tooling
для signed artifacts/identity/peer checks. Synthetic fixture reports не
подтверждают installed versions, Flash layout, RAM, GPIO/CAN, bootability или
physical state. Новых устройств/измерений нет, ordinary8f0d899 прежний.

## STM32F407 — подтверждение владельца после main b19a40b

Приняты перечисленные в таблице результаты нового задания владельца:
SWD/ST-Link V2, Cortex-M4 r0p1, device ID0x101f6413, Flash1024KiB,
напряжение3,252V, backup1048576bytes и structural vector check PASS.
Данные записаны 19 ноября2026; точная дата/команды измерения не переданы.
Агент не подключался к STM32, не повторял чтение и не открывал raw dump.

Размер1MiB больше не UNKNOWN. Он не определяет sector boundaries/erase policy,
RAM/CCM, package pins, HSE или возможность двух OTA slots. Raw device ID сохранён
как сообщён; core r0p1 не выдаётся за chip silicon/package revision. Напряжение —
один сообщённый результат, не проверка питания под нагрузкой. Подробные пределы
доказательств — [owner report](evidence/hardware/stm32f407-owner-swd/README.md).

Исторический следующий шаг этого owner report — [startup/sections/no-I/O foundation](STM32_STARTUP.md).
Текущий P0 образ и актуальные аппаратные gates описаны в начале документа.
Synthetic link fixture не использует эту1MiB как production layout и не резервирует
bootloader/app addresses. Hardware startup/clock/GPIO/CAN остаются открытыми.

[PR-07a logical transport](STM32_UPDATE_TRANSPORT.md) проверяется только
на ПК/RAM и не добавляет аппаратных результатов. Нет CAN/Flash operations,
crypto/install/commit или physical safe-state proof. Owner facts выше сохранены;
новое чтение MCU или бэкапа агентом не выполнялось.

## Границы доказательств

- Компиляция обоих SDK/профилей и host render — программные результаты.
- Фото подтверждает наличие изображения в момент съёмки, не FPS/latency.
- Структурно корректный backup не доказывает работоспособность восстановления.
- Ни эта инвентаризация, ни симуляция не разрешают включать привод.
- Следующая аппаратная работа — только отдельное разрешённое испытание;
  список неизвестных и критерии: [OPEN_QUESTIONS.md](OPEN_QUESTIONS.md).

## Базовые данные ПО

Актуальный main после согласования PR-01: `0c4168e864d4c867ba0f49a86eba72c0d59205a1`.
[PR #5](https://github.com/avlyubimov/TV4-CNC/pull/5), head
`b92c559c304f318e4a76c37f438717af2fac4124`, уже слит: координаты и исправление
Wi-Fi/ввода включены в main. Это не подтверждает их испытание на устройстве.
Версия на плате не выводится из имени main. PR-01 сохраняет код main и не
выполняет повторную прошивку.

## Первый baseline b93cf3b — 18 ноября 2026

[Sanitized evidence и ограничения](evidence/hardware/2026-11-18-b93cf3b/README.md).
Internal free около 25–27 KB, min 7796 bytes, largest block 12288 bytes:
runtime HTTPS пока блокирован memory budget/allocation review и TLS peak test.
Вторая serial выборка содержит новый boot; влияние UART open/close не изолировано,
не считать это непрерывным soak или watchdog failure. Новых serial/reset операций
агент не выполняет без согласования следующего испытания.

## PSRAM bench 1c38d1e — 18 ноября 2026

По отдельному разрешению записан rev12-memory-bench; [три цикла PASS и evidence](evidence/hardware/2026-11-18-1c38d1e-psram/README.md).
Буфер34000bytes реально выделен в PSRAM, pattern/release PASS, PSRAMfree
возвращалась к исходному значению. Bench watermark минимум2684bytes.
Владелец подтвердил сохранение работы HMI/touch/Wi-Fi. Один60s UART capture,
в нём один boot и нет ошибок; после close порт не открывали. Internal largest
всё ещё12288: TLS peak/time/budget review остаётся отдельным блокером.
На завершение теста 18 ноября оставалась 1c38d1e **memory-bench**; текущий статус ниже.

## UTC/TLS bench b085abb — 19 ноября 2026

[Разрешённая проба и numeric evidence](evidence/hardware/2026-11-19-b085abb-utc-tls/README.md).
SNTP PASS/source unauthenticated, но TLS OPEN FAIL: mbedtls_ssl_setup -0x008D,
PSA_ERROR_INSUFFICIENT_MEMORY. HTTP/сертификат не проверены. Internal window
min8795/largest sample7680bytes, monitors cleanup PASS. Это реальный blocker
runtime HTTPS; production memory budget не подтверждён. Один90s capture,
17 diagnostics/один boot; ошибки display/touch/queues/watchdog не наблюдались.
После пробы b085abb **вернули ordinary rev12 b085abb**, SDK6.1.1, 3/3 hashes verified;
UART после возврата не открывали. Владелец подтвердил главный экран/касания/Wi-Fi.
Проверка записи не равна factory restore. Старое разрешение исполнено.

Software PR-04k [исправляет allocator и SDK certificate dates](TLS_MEMORY_REVIEW.md)
только в TLS diagnostic profile. Его программные проверки сами по себе
не подтверждают hardware; последующее испытание и текущая запись — ниже.

## TLS/PSRAM bench 1bfc7e2 — 19 ноября 2026

[Отчёт и sanitized evidence](evidence/hardware/2026-11-19-1bfc7e2-tls-psram/README.md).
По отдельному разрешению испытан merged PR #22: SNTP PASS, TLS/HEAD HTTP200
PASS, cleanup/monitors PASS. Один90s capture,17diagnostics/один boot, ошибки
касаний/дисплея/очередей/watchdog не наблюдались. Прежний isolated TLS OPEN OOM
не повторился, но production gate не закрыт: internal window min3123bytes,
historical min2408,worker stack watermark912/6144bytes. Нужен memory/stack review.
После пробы возвращён **ordinary rev12 1bfc7e2**,SDK6.1.1,3/3 hashes verified,
UART больше не открывали. Владелец подтвердил HMI/touch/Wi-Fi. Это состояние на конец пробы1bfc7e2;
новых аппаратных операций/OTA install тот отчёт не разрешал. Текущий статус ниже.

PR-04l [готовит TLS headroom fix](TLS_HEADROOM.md) без новых аппаратных операций.
На момент software PR запись оставалась ordinary1bfc7e2. Последующая проба
ниже не закрывает production/CPU/worst-case budget.

## TLS headroom8f0d899 — 19 ноября 2026

[Отчёт и сравнение](evidence/hardware/2026-11-19-8f0d899-headroom/README.md).
По отдельному разрешению испытан merged PR #24: SNTP/verified HEAD200/cleanup/
monitors PASS. Один90s capture,17diagnostics/один boot, display/touch/queue/
watchdog errors не наблюдались. Internal window min3123→5307,history2408→4204,
worker stack watermark912→1840bytes; это два разных boots, не causal/production
budget. Lowest window sample уже после TLS open; header phase не снизила minimum.
После теста возвращён **ordinary rev12 8f0d899**,SDK6.1.1,3/3 hashes verified;
UART больше не открывали, владелец подтвердил HMI/touch/Wi-Fi. Это текущая запись.
Worst-case/failure/load/soak/CPU/OTA memory budget остаются открытыми.

PR-04m [добавляет программный resource guard](OTA_RESOURCE_GUARD.md), native
sampler только compiled/linked. Новых device/serial/reset/SNTP/HEAD операций
нет, текущая запись ordinary8f0d899 и её измерения не меняются.

## Software PR-07b — 20 ноября2026

[Read-only image admission](STM32_IMAGE_ADMISSION.md) добавляет только PC tests
и ARM compile. Новых hardware результатов/доступа к платам/backup reads нет.
RAM arena и code/frame metrics не подтверждают карту памяти или готовый
bootloader. Все package/HSE/erase/GPIO/CAN/recovery unknowns сохранены.

## Software PR-07c — 20 ноября2026

[Session/source handoff](STM32_UPDATE_HANDOFF.md) проверен в RAM и ARM compile,
без device/SWD/serial/reset/Flash operations. Owner факты SWD/core/rawID/Flash
1024KiB/3,252V/backup1048576bytes/vector structure остаются принятыми. Lease/
generation/receipt не подтверждают physical inhibit, RAM/CCM/erase/protection,
HSE/package/pinout/GPIO/CAN/restore. На ESP32 ordinary8f0d899 без новых записей.

## Software PR-07d — 20 ноября2026

[Vector/model preflight](STM32_IMAGE_PREFLIGHT.md) проверен только в synthetic
RAM/host/ARM compile. Не читали MCU/raw dump и не повторяли SWD/Flash/reset.
Owner SWD/core/ID/Flash1024KiB/3,252V/backup1048576bytes/vector structure facts
сохранены; RAM/CCM/package/HSE/full IRQ/pinout/erase/protection/GPIO/CAN/restore
не подтверждены. Actual alignment/map неизвестны; reference docs не заменяют
проверку платы. На ESP32 ordinary8f0d899, без новых записей.

## Software PR-07e — 20 ноября2026

[Completion/outcome](STM32_UPDATE_OUTCOME.md) проверен только в host RAM/ARM
compile. Новых device/SWD/UART/Flash/reset/backup reads нет. Owner SWD/core/ID/
Flash1024KiB/3,252V/backup1048576bytes/vector structure facts сохранены.
Package/RAM/HSE/IRQ/erase/protection/GPIO/CAN/restore и physical quiescent gate
не подтверждены; peer report/ACK не закрывает их. На ESP32 ordinary8f0d899.
