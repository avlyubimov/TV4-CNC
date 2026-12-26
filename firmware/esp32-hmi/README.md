# HMI ESP32-S3

Отдельный профиль с физическим выходом STEP описан в [порядке проверки CL57](../../docs/CL57_BENCH.md). Профиль включается явно только на автономном стенде.

## Актуальный стенд, 24 ноября 2026

На Waveshare оставлен **bench.4, OTA1 VALID**, подписанный исходный образ
`6c7b1d5` / ESP-IDF 6.1.1, схема tv4-16m-ab-v1 (factory + два OTA-слота).
Проверены signed network INSTALL, self-test/VALID, reset rollback/factory и
[CANCEL после частичной записи](../../docs/evidence/hardware/2026-11-24-esp32-partial-cancel/README.md).
Неполный неактивный OTA1 не выбран для загрузки; весь known-good OTA1 и его
исходные метаданные восстановлены, final16MiB/readback/two-NVMe PASS.
Ключ и контекст настроены только локально; ключи и дампы в Git не хранятся.

В исходниках данного этапа отмена показывает «Обновление отменено» с прежними
state/error codes, gates и 5 Hz coalescing. Это изменение проверено host/LVGL,
на плату пока не установлено. Будущий релиз требует отдельного согласования.
Physical Wi-Fi/power-loss, production budgets/policy и runtime5.3.2/FPS/latency
ещё не квалифицированы. [Активный этап](../../docs/NEXT_STAGE.md),
[аппаратный статус](../../docs/HARDWARE_STATUS.md).

Обычные headless/rev12/memory-bench/tls-bench сохраняют legacy factory2MiB.
Их flash поверх действующей A/B-разметки не выполнять. Build scripts только
собирают и проверяют, сами устройства не прошивают.

Поддерживаемые SDK: **ESP-IDF 6.1.1** и проверенный резерв **5.3.2**.
Оба профиля собираются; изображение HMI наблюдалось на плате по фото владельца.
Полная аппаратная проверка GT911/сети/performance ещё впереди: docs/HARDWARE_STATUS.md.
По умолчанию headless выполняет полный UI без GPIO/I²C/RGB/GT911/CAN.
Rev12 включает дисплей, касание и сетевую worker-задачу Wi-Fi. Команд двигателям/реальному шпинделю нет.

Исторический PR-08a: «Параметры» → Wi-Fi / «ПО и обновления». Страница показывает
local app build/SDK/profile и неизвестные STM32/CAN версии; updater ещё не
настроен. См. [контракт и host previews](../../docs/FIRMWARE_INFO_UI.md).
Она не вызывает сеть/OTA verifier/installer и не меняет физическую готовность.

## Сборка на Ubuntu установленным SDK

Из корня проекта:

```sh
TV4_IDF_PATH="$HOME/.espressif/v6.1.1/esp-idf" ./tools/build_idf.sh headless 6.1.1 local
TV4_IDF_PATH="$HOME/.espressif/v6.1.1/esp-idf" ./tools/build_idf.sh rev12 6.1.1 local
```

Можно использовать активный IDF_PATH; скрипт проверит точную версию.
Результаты: build-idf-6.1.1-headless/ и build-idf-6.1.1-rev12/.
Скрипт запускает только build, затем проверку файлов. Flash/monitor отсутствуют.

## Docker и резерв 5.3.2

```sh
./tools/build_idf.sh headless 6.1.1 docker
./tools/build_idf.sh rev12 6.1.1 docker
./tools/build_idf.sh headless 5.3.2 docker
./tools/build_idf.sh rev12 5.3.2 docker
```

Официальные image закреплены SHA-256 digest. Версии библиотек: LVGL 9.2.2,
esp_lcd_touch 1.2.1, GT911 1.1.3; CMake выбирает отдельный точный lock для каждого
SDK из locks/. Каждый профиль имеет собственный sdkconfig внутри build tree.
Не переносить старый sdkconfig из другого профиля: сохранённые значения имеют
приоритет над defaults. Старый общий dependencies.lock больше не используется.

## Память и устройства

Все новые сборки нацелены на Flash **16 МБ**, соответствующую сохранённому
заводскому бэкапу. В legacy ordinary profiles single factory app имеет 2 МиБ
по адресу0x10000, оставшаяся Flash не размечена. В rev12-ota и на текущей плате
действует отдельная factory+A/B карта, указанная выше. Инспектор проверяет sdkconfig, заголовки app и
bootloader, ESP32-S3 chip id, размеры разделов и заполнение app partition.
Rev12 требует octal PSRAM 80 MHz; headless не инициализирует PSRAM.

Бэкап заводской Flash **завершён**, 16 777 216 байт, SHA-256 совпал с сохранённым:
см. docs/BACKUP_STATUS.md. Сам образ исключён из Git. Восстановление не
испытывалось. Владелец отдельно выполнил запись HMI и предоставил фото.
Скрипт сборки не исполняет команды flash, которые печатает IDF.
В PR-01 нет подключения/прошивки; для новых операций нужно отдельное разрешение.

Миграция, версии и все результаты: docs/IDF_611_COMPATIBILITY.md.
Схема/адаптер: docs/BOARD_ADAPTER.md; процедура отката: docs/BOARD_VERIFICATION.md.

## Host tests

```sh
git clone https://github.com/lvgl/lvgl.git ../lvgl
git -C ../lvgl checkout 7f07a129e8d77f4984fff8e623fd5be18ff42e74
cmake -S . -B build-host -G Ninja -DLVGL_DIR="$(realpath ../lvgl)"
cmake --build build-host -j 4
ctest --test-dir build-host --output-on-failure
```

Полный host набор с LVGL содержит19 CTest suites: ядро, инспектор/review-кандидаты
сборок, Wi-Fi profiles, LVGL32/RGB565, диагностика, OTA crypto/manifest/stream/
HTTP/session/memory/time/SNTP/TLS/resource checks и STM32 supervisor.
Есть проверки кириллицы/глифов, границ надписей/кнопок, отказов, локализации,
журнала и редактирования инструмента. CI повторяет тесты с ASan/UBSan/LSan.
Кадры PPM в build-host/ являются рендером ПК, не фото работающей платы.

## Потоки и производительность

app_main — единственный владелец LVGL. GT911 опрашивается отдельной задачей;
UI читает статическую очередь длиной 1 без I²C/ожиданий. 500 мс без корректных
данных защёлкивают ошибку, сброс не перезапускает симуляцию. Лог измеряет кадры,
время рендера, heap и задержку событие→обработчик только на выполняемом устройстве.
На плате эти показатели ещё не измерялись; отсутствие физической регрессии не
утверждается. Один framebuffer по-прежнему допускает tearing.

## Интерфейс и ресурсы

В main работают Главная, Инструмент, Диагностика, Журнал, Wi-Fi в Параметрах
и экран загрузки. Параметры станка ещё не реализованы.
Координаты X и Z, обороты и подача видны в верхней строке во всех разделах.
Координаты и скорости отражают локальные данные панели. Строка внизу
показывает связь с контроллером, время работы и состояние панели.
На «Главной» кнопки перемещения объединены по осям, а шаг выбирается ниже.
В блоке «Система координат» можно переключить отсчёт и подтвердить изменение
нуля детали по X, Z или обеим осям. Разделы открываются из левого меню,
кнопка Wi‑Fi в верхней строке ведёт на настройки сети.

На панели четыре записи инструментов и выбранный инструмент сохраняются
в отдельном ключе NVS. При запуске читается вся таблица. Запись выполняется
в фоновой задаче после «Сохранить» или «Сделать активным». Строка под
заголовком показывает состояние записи. При ошибке записи принятые
коррекции доступны в ОЗУ, сохранение можно повторить. Неизвестный формат
сохранённой таблицы переводит экран в режим ОЗУ с прежней записью на месте.

Коррекции относятся к макету и не применяются к координатам. Журнал и
редактируемый черновик хранятся в ОЗУ. Симулятор LVGL работает в ОЗУ.

«Инструмент → Резьбы» открывает справочник распространённых размеров.
Выберите группу и обозначение. Для метрической резьбы доступны основной
и мелкие шаги, для дюймовой — варианты UNC и UNF с числом ниток на дюйм.
Группа «Трубная G» показывает номинальный трубный размер и число ниток на дюйм.
В группах «Коническая R» и «Трубная NPT» доступны типоразмеры от 1/8″ до 2″.
NPT использует 11,5 ниток на дюйм у размеров 1″, 1¼″, 1½″ и 2″.

Вкладка «Ходовая Tr» содержит восемь ходовых трапецеидальных размеров
с основным профилем 30°. Размеры сверены с каталогом igus, форма и назначение
соответствуют серии ISO 2901/2902.
[ISO 2901:2016](https://www.iso.org/standard/68337.html),
[ISO 2902:2016](https://www.iso.org/standard/70093.html),
[размеры Tr от igus](https://www.igus.com/linear-bearings/lead-screw-units-trapezoid-spindle-technical-data).

Для выбранного шага панель показывает расчётный осевой ход однозаходной
резьбы за 1, 5 или 10 оборотов. Дюймовое значение рассчитывается по
`25,4 мм × число оборотов / TPI`, затем округляется до 0,001 мм. Выбор
сохраняется, пока панель включена. Справочник работает без сети и карты
памяти. Параметры станка и инструмента с этого экрана не изменяются.

«Профиль» показывает три шага выбранной резьбы в продольном сечении.
У M и UNC/UNF показан основной профиль с углом 60°, у трубной G —
скруглённый профиль Whitworth с углом 55°. У Tr показывается основной
трапецеидальный профиль с углом 30°. Шаг и выбранный размер
сохраняются при переключении между профилем и расчётом хода. Чертёж
показывает основной профиль. Посадка, допуски и форма инструмента
для него не рассчитываются.
[ISO 68-1:2023](https://www.iso.org/standard/85107.html),
[ASME B1.1](https://www.asme.org/codes-standards/find-codes-standards/b1-1-unified-inch-screw-threads-un-unr-thread-form),
[ISO 228-1](https://www.iso.org/standard/33777.html).

Эскизы R и NPT показывают профиль наружной конической резьбы. Диаметр
меняется на 1 мм на каждые 16 мм вдоль оси. У R скругления и угол 55°,
у NPT плоские вершины и впадины с углом 60°. Номинальный трубный размер
следует читать как обозначение. На эскизе отсутствуют размеры калибра,
длины свинчивания и контрольные диаметры.

Источники таблиц.

- Метрические шаги — [ISO 261](https://www.iso.org/standard/4165.html), [таблица ISO 262 Bossard](https://www.bossard.com/ch-en/-/media/bossard-group/website/documents/technical-resources/en/f-079-en.pdf#page=2) и [таблица мелких шагов Radii](https://www.radii.com.mx/en/tools/reference-tables/iso-261-metric-threads).
- UNC и UNF — [справочник Walter](https://cdn.walter-tools.com/files/sitecollectiondocuments/downloads/global/manuals/en-gb/technical-compendium-threading-2024-en.pdf#page=87).
- Трубная G — [ISO 228-1](https://www.iso.org/standard/33777.html) и [таблица Micro Components](https://www.micro-components.com/resources/threads/whitworth-pipe-thread/).
- Трубная R — [ISO 7-1](https://www.iso.org/standard/20819.html) и [таблица Micro Components](https://www.micro-components.com/resources/threads/tapered-whitworth-pipe-thread/).
- Трубная NPT — [ASME B1.20.1](https://www.asme.org/codes-standards/find-codes-standards/b1201-pipe-threads-general-purpose-inch) и [таблица номинальных шагов](https://teshigroup.com/dimensional-standards/npt-thread-dimensions-asme-b1-20-1/).

### Библиотека деталей

«Инструмент → Детали» открывает встроенный каталог. Его эскизы и размеры
доступны сразу после загрузки панели.

- **Конусы.** Для серии конусностей `1:5`, `1:10`, `1:20`, `1:50` можно выбрать
  малый диаметр и длину. Большой диаметр вычисляется как `D = d + L/n`.
  Эскиз показывает продольное сечение усечённого конуса.
  [ISO 1119:2011](https://www.iso.org/standard/54835.html).
- **Конусы Морзе.** MT0–MT6, диаметр D калибровочной плоскости и стандартная
  конусность. Сечение строится на выбранном участке 10, 20 или 30 мм в
  сторону малого диаметра. Продольная длина выбирается для просмотра.
  [ISO 296:1991](https://www.iso.org/standard/4224.html),
  [каталог DIN 228](https://www.guhring.com/media/support/DIN-228.pdf),
  [справочник конусностей](https://www.cgtk.co.uk/metalwork/data/morse).
- **Сферы.** Библиотека содержит выбор диаметра из ряда R10, круговое
  сечение и расчёт радиуса `R = D/2`. Посадки и класс точности шара
  задаются в отдельной спецификации изделия.
  [ISO 3:1973](https://www.iso.org/standard/3564.html).
- **Подшипники.** Для типоразмеров 608, 6000, 6201 и 6202 доступны диаметры
  отверстия и наружной поверхности, ширина, продольное сечение габарита
  и торцевой вид.
  [ISO 15:2017](https://www.iso.org/standard/69977.html),
  [габариты SKF](https://www.skf.com/caribbean/products/rolling-bearings/engineered-products/hybrid-bearings).
- **Шайбы.** Номинальные размеры нормального ряда от M4 до M20 можно
  посмотреть в сечении и с торца.
  [ISO 7089:2000](https://www.iso.org/standard/13666.html),
  [размерный ряд Würth](https://www.wuerth-industrie.nl/web/media/downloads/pdf/exclude/Verbindungselemente.pdf#page=93).
- **Канавки под стопорные кольца.** Четыре размера Rotor Clip DSH для
  валов (DIN 471) и четыре DHO для отверстий (DIN 472). Панель показывает
  номинальный диаметр детали, диапазон диаметра канавки Dg и минимальную
  ширину m. Эскиз показывает сечение у поверхности детали при наименьшей
  глубине из указанного диапазона.
  [DSH-10](https://www.rotorclip.com/product/dsh-10/),
  [DSH-12](https://www.rotorclip.com/de/product-de/dsh-12/),
  [DSH-16](https://www.rotorclip.com/product/dsh-16/),
  [DSH-20](https://www.rotorclip.com/product/dsh-20/),
  [DHO-12](https://www.rotorclip.com/product/dho-12/),
  [DHO-16](https://www.rotorclip.com/product/dho-16/),
  [DHO-20](https://www.rotorclip.com/product/dho-20/),
  [DHO-25](https://www.rotorclip.com/product/dho-25/).

Каждый эскиз относится к выбранным размерам. Класс допуска, материал и
конструкция покупного изделия сверяются по его спецификации. Экран
служит для выбора и просмотра геометрии.

В «Журнале» фильтр «Связь» показывает только наблюдавшиеся переходы реальных
интерфейсов. На CAN-профиле это появление и потеря heartbeat контроллера.
Для Wi-Fi отображается получение IP и переход из подключённого состояния
по периодическому снимку. При запуске без сети запись о потере не создаётся.
Время указано от запуска. Фильтр работает с последними 32 общими событиями,
сетевые имена и IP-адреса в журнал не копируются.
«Диагностика → CAN» показывает состояние контроллера TWAI отдельно от приёма
heartbeat. Спустя 500 мс без свежей последовательности статус связи
сбрасывается, даже если TWAI остаётся в рабочем состоянии.
Счётчики кадров и ошибок обновляются примерно раз в секунду. Считаются
heartbeat-кадры с корректным форматом, ошибки формата на том же CAN ID,
ошибки шины, текущее значение REC, пропуски RX и переполнения FIFO.
При недоступном драйвере значения отображаются как «н/д».
[Поля состояния TWAI](https://docs.espressif.com/projects/esp-idf/en/v5.3.2/esp32s3/api-reference/peripherals/twai.html#structures).

Детали SOFTWARE_STAGE_002/003.md в docs/.
Шрифты DejaVu с Ё/ё, лицензия в assets/FONT-LICENSE.txt. Процедурные значки:
tools/generate_icons.py; RGB565 иллюстрация: tools/prepare_photo.py и
assets/IMAGE-PROVENANCE.md. Исходный PNG не включается в бинарник.

Настройка сети: [Wi-Fi](../../docs/WIFI.md). Новый Wi-Fi build требует таблицу
разделов с app 2 МиБ. Старый sdkconfig с app 1 МиБ нужно перегенерировать.

Будущая OTA A/B и отдельная USB-миграция описаны в
[OTA_ARCHITECTURE](../../docs/OTA_ARCHITECTURE.md). Эта документация не меняет
действующий factory 2 МиБ. Правила модуля: [AGENTS.md](AGENTS.md).

Диагностика → «Ресурсы» и bounded worker serial export schema=1 добавлены в
PR-03: [HMI_PERFORMANCE](../../docs/HMI_PERFORMANCE.md). Программные окна
не заменяют per-core CPU/физическую latency/scanout; аппаратные замеры открыты.

PR-04a добавляет только OTA verification primitives и неактивный layout candidate:
[OTA_VERIFICATION](../../docs/OTA_VERIFICATION.md). Активный factory 2 МиБ
сохранён; install/HTTPS/rollback пока отсутствуют. Host CMake теперь требует
OpenSSL development library >=3.0 и CLI для crypto/candidate тестов.

PR-04b: [native signed manifest policy](../../docs/OTA_MANIFEST_POLICY.md).
Новый cJSON v1.7.19 vendored с MIT/license/SHA checks и изоляцией символов;
installer и runtime calls в UI/сети не добавлены.

PR-04c: [read-only image stream](../../docs/OTA_IMAGE_STREAM.md). Полный образ
не хранится firmware verifier в RAM; storage/HTTP/installer не добавлены.

## Дата и время

Когда Wi-Fi получает IPv4, обычные сетевые профили синхронизируют часы
интерфейса с `time.cloudflare.com` по SNTP. На панели отображается местное
время Алматы (UTC+05:00) и дата. Пока ответа нет, поле «С запуска» показывает
время работы. Успешная синхронизация повторяется через час, после сетевой
ошибки новый запрос возможен через 70 секунд. При потере Wi-Fi часы идут
от монотонного таймера до 24 часов после последней синхронизации, затем
возвращается время работы. После отключения питания нужна новая синхронизация.
Профили замера памяти и TLS показывают время работы, поскольку у них своё
расписание сетевых запросов и замеров.

SNTP здесь снабжает данными только часы панели. Отдельный запрос lwIP не
меняет системное UTC, источник времени OTA, проверку TLS или локальную
политику. Разделение сохраняется даже при одновременной работе OTA.
[Служба времени Cloudflare](https://developers.cloudflare.com/time-services/ntp/usage/),
[часовой пояс Казахстана](https://www.gov.kz/org/mfa-jakarta/press/news/details/715495?lang=en).

## Показания на панели

На Waveshare X/Z — локальный счётчик панели с началом в 0,000 мм.
Кнопки осей меняют этот счётчик, а ноль детали меняет локальную систему
отсчёта. «Локальное S» задаётся на панели. Пока STM32 передаёт только CAN
heartbeat, в верхних полях измеренных оборотов и подачи, а также в нижних
полях температуры и напряжения показано «н/д». Значок CAN сообщает о связи.

## Просмотр программ с microSD

«Программа» открывается из левого меню. В стендовом
профиле Waveshare Rev 1.2 вставьте карту FAT32 и нажмите «Обновить список».
В списке сначала идут папки, затем программы .nc, .ngc, .tap и .gcode.

После обновления строка состояния показывает физическую ёмкость microSD в
десятичных ГБ по регистру CSD. Свободное место не вычисляется. Числа папок
и программ относятся ко всему текущему каталогу после фильтрации имён. При
достижении лимита сканирования панель предупреждает о неполном списке.
Подходящий по расширению файл попадает в список до разбора его содержимого.
При открытии текста видны размер файла в байтах и номер первой строки страницы.

Для проверки без привода при выключенной панели вставьте FAT32-карту, на которую
заранее скопирован [TV4TEST.NC](../../examples/microsd/TV4TEST.NC) в корень.
После запуска откройте «Программа» → «Обновить список» → TV4TEST.NC.
«Текст далее» покажет строку 11 `(MICROSD READ OK)`. «Траектория» показывает
четыре точки, радиус X 25–33 мм и Z от −30 до 2 мм. Это пример только для
предпросмотра на панели. Он содержит координаты и не предназначен для запуска
на оборудовании. Для проверки карты не требуется включать драйвер CL57.

В каждой группе элементы сортируются по имени. Строка со знаком «/» открывает
папку. Текущий путь виден над списком, кнопка «Уровень выше» возвращает
в родительский каталог. «Пред. файлы» и «След. файлы» листают текущий каталог
по четыре позиции. Для каждого каталога просматривается до 256 записей.
Имена до 63 байт в UTF-8 поддерживают латиницу, русский алфавит (включая Ё),
цифры, пробел, точку, дефис и подчёркивание. Путь от корня карты — до 127 байт.
Для сборок со старым sdkconfig пересоздайте конфигурацию профиля с defaults
`sdkconfig.program-sd`, где включён `CONFIG_FATFS_API_ENCODING_UTF_8=y`.
[Кодировка имён FatFs](https://docs.espressif.com/projects/esp-idf/en/v5.3.2/esp32s3/api-reference/kconfig.html#config-fatfs-api-encoding).

Нажатие на файл открывает десять строк просмотра. Длинная исходная строка
переносится с сохранением номера и читается до конца вместе с остальным
текстом. Кнопка «Текст далее» запрашивает следующую страницу, «Текст назад»
хранит до 16 предыдущих переходов, «К началу» возвращает первую страницу.
При изменении размера или времени изменения файла панель закрывает просмотр
и предлагает обновить список. Карта читается по запросу в фоновой задаче.

### График координат X/Z

«Траектория» строит одинаково масштабированную проекцию G0–G3 по значениям
X/Z из файла. Ход G0 отмечен серым, G1/G2/G3 — голубым. Начальная точка появляется
после первого задания обеих абсолютных координат. Кнопка «К тексту»
возвращает текущую страницу просмотра.

На графике нажмите «След. ход», чтобы выделить первый участок жёлтым.
«Пред. ход» с первого участка возвращает общий вид. Одна дуга G2 или G3
выбирается целиком. В заголовке видны действующий G-код и конечные координаты
в миллиметрах. В режиме G7 панель показывает радиус X, поэтому при X50
на графике будет 25,000 мм. Первая известная точка задаёт начало графика.

Кнопка «К строке …» открывает исходный кадр с карты в первой строке страницы.
Номер отсчитывается от начала файла, включая комментарии и пустые строки,
и может отличаться от номера N в тексте. Перед переходом панель проверяет
размер и метку времени файла. Кнопка «Текст назад» возвращает предыдущую страницу.
Для проверки на TV4TEST.NC выберите второй ход и нажмите «К строке 5».
Появится `G1 X50 Z-30`. Перелистывание участков выполняется в памяти экрана,
чтение карты нужно при открытии исходника. Все действия относятся к просмотру.

При повторном нажатии «Траектория» из открытого кадра восстанавливается
выбранный ход, если после повторного чтения его строка и смещение совпадают.
Для проверки синтаксиса или неподдерживаемой команды на месте графика виден
фрагмент первой проблемной строки. «К строке …» запрашивает исходный текст
этой строки. Неподдерживаемый код может быть допустим в другом диалекте.
Пустой график и отказ по полному размеру файла не дают ложной ссылки на строку.
Частичная траектория при ошибке не показывается.

Используется ограниченный набор RS274/NGC для X/Z, включая G18, G20/G21,
G90/G91, токарные режимы G7/G8 и команды подачи, шпинделя и завершения.
Начальные единицы — миллиметры, координаты — абсолютные, X — радиус.
В режиме G7 конечные и относительные X переводятся из диаметра в радиус.
Значения I/K и R для дуг G2/G3 сохраняют геометрический смысл. Над графиком
виден диапазон его точек по X (радиус) и Z в миллиметрах. Для дуг этот диапазон
относится к аппроксимированной линии. На график попадают только численные
координаты программы, без расчёта коррекций, размеров детали и журналирования
движения. Для дуг G2/G3 в плоскости X/Z поддерживаются I/K, G90.1/G91.1 и
знаковый R. Дуги на экране аппроксимируются отрезками с шагом до 15°.
Циклы, многовитковые дуги, выражения и другие неподдерживаемые команды
показывают номер строки. При чтении файла проверяется сохранённая пара размера и даты
изменения. Лимит — 64 КиБ, 96 точек и 159 байт на строку.
[Справочник G-кодов LinuxCNC](https://linuxcnc.org/docs/stable/html/gcode/g-code.html),
[особенности токарных дуг](https://linuxcnc.org/docs/stable/html/lathe/lathe-user.html).

```sh
TV4_PROGRAM_SD=1 ./tools/build_idf.sh rev12-ota 6.1.1 local
TV4_PROGRAM_SD=1 ./tools/build_idf.sh rev12-ota 5.3.2 docker
```

Разводка SPI2 использует GPIO11, GPIO12, GPIO13 и EXIO4 расширителя CH422G.
Режим ограничен просмотром файлов. Форматирование, редактирование и
исполнение недоступны. Проверка на реальной карте остаётся стендовым этапом.
[Схема интерфейсов Waveshare](https://docs.waveshare.com/ESP32-S3-Touch-LCD-7/#tf-card-interface).
[Подключение FATFS через SPI в ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/storage/fatfs.html).

## PR-04d — signature envelope / HTTPS

Добавлены bounded конверт подписи и read-only HTTPS transport primitives.
Не подключены к app_main/UI, нет discovery/OTA Manager/installer/Flash writes.
[Контракт, проверки и ограничения](../../docs/OTA_HTTPS.md).

## PR-04e — read-only session

Единая worker-only операция связывает metadata/envelope/policy/image checks,
общий timeout/cancel, cleanup и terminal result. Нет runtime task/UI/install.
[Контракт, evidence и board gate](../../docs/OTA_SESSION.md).

## PR-04f — PSRAM-only session workspace

Добавлены bounded allocation/lifetime, explicit reviewed headroom policy и
ELF target sizeof check. Нет internal fallback, runtime calls или installer.
[Контракт, evidence и оставшиеся ограничения](../../docs/OTA_MEMORY.md).

## PR-04g — explicit memory bench profile

Добавлен rev12-memory-bench: три bounded allocation/pattern/release cycles в
worker после 15 секунд работы UI. Обычные headless/rev12 отключены от probe.
Нет HTTPS/session_run/Flash/boot operations. [Контракт и board procedure](../../docs/OTA_MEMORY_BENCH.md).

## PR-04h — time gate для native HTTPS

Свежая local provenance/age/skew anchor проверяется вокруг backend I/O и final
cleanup; boolean hint не даёт native transport разрешения без anchor. Нет
SNTP/clock updates/runtime UI. [Контракт и evidence](../../docs/TLS_TIME_GATE.md).

## PR-04i — bounded SNTP source

Worker-only lifecycle с deadline/cancel/cleanup и SDK TCP/IP ownership.
Mark SNTP_UNAUTHENTICATED после stop/sample/policy; нет startup/UI/TLS trigger.
[Контракт, evidence и ограничения](../../docs/SNTP_SOURCE.md).

## PR-04j — отдельный UTC/TLS bench

rev12-tls-bench выполняет one-shot SNTP/verified HEAD и heap-window snapshots
в worker. Ordinary profiles off, без response body/OTA install.
[Policy, scope, evidence и hardware gate](../../docs/UTC_TLS_BENCH.md).

PR-04k: [PSRAM-only mbedTLS / X.509 validity dates](../../docs/TLS_MEMORY_REVIEW.md)
только в TLS bench overlay, не в обычном HMI. При старом sdkconfig необходимо
перегенерировать именно этот профиль; compile/validator guard запрещает обход.
[Аппаратная проба1bfc7e2](../../docs/evidence/hardware/2026-11-19-1bfc7e2-tls-psram/README.md)
дала verified HEAD200 PASS, но internal heap/stack запас ограничен. Возвращён
ordinary rev12 1bfc7e2,owner HMI/touch/Wi-Fi PASS; production budget открыт.

PR-04l: [TLS worker headroom](../../docs/TLS_HEADROOM.md) — HTTP RX2048,
compact online getter и finite stage diagnostics. Stack/TLS/DMA reserve прежние,
[Новый test8f0d899](../../docs/evidence/hardware/2026-11-19-8f0d899-headroom/README.md)
подтвердил HEAD200 и наблюдаемый запас5307/window/1840stackbytes. Production
budget открыт; текущая запись ordinary8f0d899,owner HMI/touch/Wi-Fi PASS.

PR-05a: [metadata-only review bundles](../../docs/BUILD_CANDIDATES.md) для8 SDK/
profile вариантов; offline full app/ELF/source checks и pinned Actions. Git display
version linked worktree передаётся в Docker. Нет binary Releases/signing/install.

PR-04m: [resource-checked session](../../docs/OTA_RESOURCE_GUARD.md) с local
reviewed policy/current heap/stack и sticky failure. Native sampler только
compile/link, runtime callers/production floors не добавлены; плата ordinary8f0d899.
