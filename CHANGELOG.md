# Version history · История версий

## [Version 0.3](https://github.com/aboba017/hello-neighbor-online/releases/tag/v0.3)

### Co-op fixes and live poses

#### Added

- The host can select a nearby visible client as the Neighbor’s target and request a route on the game’s navigation mesh. A capture event goes to that player and is handled once.
- A cutscene exit counter tracks the remaining viewers. Players who skip wait for everyone else to finish or skip. A disconnect updates the group.
- The host streams the Neighbor’s skeletal pose, eye state and facial morph weights, including when the host is looking away.

#### Fixed

- The mod now transmits live player bone transforms and the game’s item transforms. This replaces the old item-name guesses and fixed right-palm attachment.
- Door changes now use the game’s animated opening and closing path on the receiving device.
- Corrected the ARM64 transform layout that made remote avatars appear flattened in a test build.
- Added an explicit way to join a scene from the invite when local save progress has already skipped the intro.

#### Testing and limitations

Two Android emulators were used to check skipping as host and as client, the Act I window sequence, a client capture, changing facial weights and matching door commands. Four-player lobby, disconnect, packet validation and replay tests passed. This is a test release. **Known grip issue** — in a two-device test, a trash can lid appeared beside the remote player while the hand missed its handle. First-person hand poses still need work. Other items, story branches and performance on physical devices need more testing.

**Update the whole group to 0.3.** Network packets are incompatible with 0.1 and 0.2.

---

### Исправления кооператива и анимаций

#### Добавлено

- Хост может выбрать целью Соседа видимого игрока рядом и построить маршрут к нему по навигационной сетке игры. Событие поимки адресовано выбранному игроку и обрабатывается один раз.
- Счётчик ожидания после пропуска катсцены. Пропустивший ждёт, пока остальные досмотрят ролик или тоже его пропустят. Вышедшие игроки исключаются из группы.
- Хост передаёт движения Соседа, состояние глаз и параметры мимики, даже когда сам смотрит в другую сторону.

#### Исправлено

- Мод передаёт данные костей игрока и положение, поворот и масштаб частей предмета. Убраны подбор хватки по названию и фиксированная привязка всех вещей к правой ладони.
- На принимающем устройстве двери используют штатное анимированное открывание и закрывание.
- Исправлено чтение масштаба модели на ARM64. Из-за неправильного смещения данных в тестовой сборке персонаж выглядел плоским.
- Если сохранение уже пропустило вступление, подключиться к ожиданию можно через приглашение.

#### Проверка и ограничения

На двух эмуляторах Android проверены пропуск со стороны хоста и клиента, сцена с окном в первом акте, поимка клиента, изменение параметров мимики и совпадение команд дверей. Прошли тесты лобби на четыре места, отключения игроков, проверки пакетов и повторной доставки событий. Это тестовый релиз. **Известная проблема с хваткой** — при проверке на двух устройствах крышка мусорного бака отображалась рядом с игроком, но кисть не совпадала с ручкой. Нужна доработка позы рук. Остальные предметы, сюжетные ветки и производительность на настоящих телефонах требуют дополнительной проверки.

**Обновите всю группу до 0.3.** Версии 0.1 и 0.2 используют другие сетевые пакеты.

## [Version 0.2](https://github.com/aboba017/hello-neighbor-online/releases/tag/v0.2)

### Story and player actions

#### Added

- Waiting areas at supported cutscenes and chapter transitions. Players already there see a count. The others get a notification and a teleport button.
- A shared cutscene start with playback speed correction.
- Remote jump, landing and pickup animations, plus a first pass at displaying the selected inventory item.

#### Fixed

- Local story scripts can control the Neighbor during the prologue window sequence and scripted grab.
- A player leaving the session no longer counts toward the waiting group.
- Added a correction for the Neighbor jumping back to his starting point after a host capture.

#### Known issues

Skipping a movie early can still split the group. Some props use a generic grip, remote Neighbor expressions can be missing and doors can snap. The installer uses a repack of the preserved 0.2 sources.

---

### Сюжет и действия игроков

#### Добавлено

- Ожидание у поддерживаемых катсцен и переходов между главами. Пришедшие видят счётчик. Остальные получают уведомление и кнопку телепортации.
- Общий запуск катсцены и коррекция скорости воспроизведения.
- Анимации прыжка, приземления и подбора. Другие игроки впервые видят выбранный предмет.

#### Исправлено

- Сюжетные скрипты управляют Соседом во время сцены с окном и захватом в прологе.
- Вышедший игрок больше не учитывается при ожидании группы.
- Добавлена коррекция возврата Соседа на стартовую позицию после поимки хоста.

#### Известные проблемы

После пропуска ролика игроки ещё могут разойтись. Для части предметов используется общая хватка. У клиента может отсутствовать мимика Соседа, а двери могут закрываться рывком. Установщик использует пересборку сохранённых исходников 0.2.

## [Version 0.1](https://github.com/aboba017/hello-neighbor-online/releases/tag/v0.1)

### First LAN build

#### Added

- Two to four players on one Wi-Fi network or hotspot. Create a lobby, find it automatically or connect by local IPv4.
- Nickname setup, in-game name tags, shared character models and basic idle, walking, running and crouching animations.
- Host-selected chapters, readiness checks and a return-to-lobby command.
- Initial world synchronization for the Neighbor, doors, windows, locks, boards, traps, inventory ownership and movable objects.

#### Known issues

Cutscenes can diverge. Other players cannot see a held object or a jump correctly. The Neighbor primarily reacts to the host, and remote doors can snap.

**Archive note.** This is a reconstruction of the first feature set. The original signed 0.1 APK was overwritten during development. This release has a new build and checksum.

---

### Первая версия кооператива

#### Добавлено

- Лобби на 2–4 человека по Wi-Fi или через точку доступа, автоматический поиск и подключение по локальному IP.
- Настройка ника, подписи над игроками, общая модель и базовые анимации стояния, ходьбы, бега и приседания.
- Выбор главы хостом, проверка готовности и возврат группы в лобби.
- Первая синхронизация Соседа, дверей, окон, замков, досок, капканов, владения предметами и физики объектов.

#### Известные проблемы

Катсцены могут расходиться. У других игроков неверно отображаются прыжки и предметы в руках. Сосед в основном реагирует на хоста. Двери у клиента могут закрываться резко.

**Об архивной версии.** Исходный подписанный APK 0.1 был перезаписан. Здесь восстановлены функции первой версии и выполнена новая сборка с другой контрольной суммой.
