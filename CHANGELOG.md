# Version history · История версий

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
