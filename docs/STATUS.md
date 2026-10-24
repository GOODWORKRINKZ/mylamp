# Project Status

Этот документ фиксирует реальное состояние `mylamp` на текущий момент, без маркетинга и без обещаний «почти готово» там, где код ещё не доведён до конца.

## Уже работает

### Firmware foundation

- базовая сборка под `esp32-c3-supermini-dev`;
- аппаратные константы и runtime-конфиг;
- логическая поверхность `32x16` поверх двух панелей `16x16`;
- сетевой и time runtime;
- синхронизация времени через HTTP Date header (NTP по UDP заблокирован сетью);
- polling AHT30;
- web server и набор API для статуса, времени, preset-ов и playlist-ов.

### Live coding runtime на устройстве

- DSL парсер, компилятор и executor работают на ESP32;
- `POST /api/live/validate` — реальная валидация с диагностикой (номер строки, текст ошибки);
- `POST /api/live/run` — компиляция и запуск эффекта на лампе;
- `GET /api/frame` — текущий кадр (16×32×RGB) для превью в браузере;
- движок выражений: плоское (нерекурсивное) вычисление, свёртка констант, табличные `sin`/`cos`, вынос не зависящих от пикселя подвыражений из per-pixel цикла;
- пиксельный проход считается в fixed-point Q20.12 (`int32`, насыщение вместо переполнения); кадровый проход остаётся во float, а значения на границе приводятся по периоду потребителя (`sin` → 2π, hue → 360, `fract` → 1, `noise` → 65536), поэтому `t * k` не переполняется;
- операторы: `+ - * / %`, сравнения, `&& || !`, `if(...)`;
- функции: `sin cos abs min max clamp mix smoothstep ease floor fract sqrt pow fmod step tri noise dist random randf temp() humidity()`;
- слой: `color`, `x`, `y`, `scale`, `rotation`, `alpha` (в том числе per-pixel), `smooth` (субпиксельный рендер), `blend`, `z`, `frame`, `visible`;
- `canvas { fade }` — хвосты между кадрами; `clock { enabled, z, alpha, blend }`;
- `for` с `<=`, обратным шагом и любым именем переменной (переменная связывается как константа, без текстовой подстановки);
- комментарии `//`, свойства без пробелов вокруг `=`;
- `t` отсчитывается от запуска эффекта (интро и точность float не зависят от аплайма);
- переменные `x`, `y`, `nx`, `ny` совпадают по осям со свойствами слоя (x — вокруг цилиндра, y — высота).

### Frontend

- локальный frontend на Vite + TypeScript;
- живое превью кадра лампы (развёртка и псевдо-3D цилиндр), FPS и время кадра;
- слайдер яркости (`/api/settings/display`, сохраняется в NVS);
- Live-режим (автозапуск при правках), Ctrl+Enter / Ctrl+S, Tab и автоотступ, автосохранение черновика;
- демо-эффекты берутся из `resources/demo/*.lux` — тот же код компилируют native-тесты;
- editor-first UI для написания эффектов;
- быстрые кнопки Wi-Fi, timezone и OTA в шапке;
- правая tabbed-панель `Идеи` / `Лампа` / `Справка` рядом с редактором;
- кнопки `Проверить`, `Запустить`, `Сохранить`, `Новый`;
- preset manager UI: список, открытие в редактор, активация на лампе, удаление, подсветка активного preset-а;
- playlist manager UI: список, запуск, остановка, удаление, inline editor для `repeat` и entries;
- OTA UI: retry/recovery flow после install, mock-сценарий ошибки обновления;
- mock backend для локальной разработки без железа;
- сценарии `happy-path`, `autoplay`, `dsl-error`, `offline-ish`, `sensor-missing`.

### Render pipeline

- effect/render pipeline разделён на effect pass, overlay pass и commit stage;
- clock overlay рисуется поверх эффекта в firmware runtime;
- framebuffer очищается при переключении эффектов (EffectRegistry) и при переходе Live→Compiled;
- глубина рекурсии DSL-выражений ограничена 64 уровнями (`kMaxExpressionDepth` в `AppConfig.h`);
- frame rate capped на ~62.5 FPS (`kTargetFrameTimeUs = 16000` в `AppConfig.h`) для простых эффектов;
- есть unit tests для overlay rendering.

### Debug hygiene

- serial heartbeat, boot banner и отладочные сообщения файловой системы — только в dev-сборках (`#if APP_IS_DEV`);
- release-сборка (`esp32-c3-supermini-release`) выдаёт чистый serial output (только ошибки);
- визуальный дебаг-паттерн (AlternatingColumnsEffect) удалён из активного использования, класс сохранён для тестов.

### Workflow

- можно локально писать DSL и гонять UI без устройства;
- можно сохранять preset-ы через существующий API;
- можно управлять playlist-ами из browser UI;
- release contract и базовый CI/release flow документированы;
- можно использовать `docs/LLM_EFFECT_PROMPT.md` как жёсткий шаблон для генерации эффектов.

## Частично готово

### OTA direction

- release contract, frontend UX и CI-пайплайн уже есть;
- dev/stable channels и GitHub Release публикация описаны и частично автоматизированы;
- но полный production-grade update path с device-side safety guarantees и rollback strategy ещё не закрыт end-to-end.

### Product polish

- editor workflow рабочий, но без локального diff/sync UX между текущим текстом и сохранённым preset;
- playlist/preset UI закрывает основной сценарий, но без расширенных шаблонов, истории и revert flow;
- roadmap blocks 1-5 исполнены, следующий backlog уже про polish и production hardening.

### Хранилище

- раздел `littlefs` монтируется по своей метке (раньше `LittleFS.begin(true)` искал `spiffs`, и хранилище молча не работало);
- `LittleFsFileStore::list()` возвращает полные пути (Arduino-ESP32 2.x отдаёт из `File::name()` только имя файла, из-за чего списки пресетов и плейлистов были пустыми);
- при первом монтировании раздел форматируется и засеивается заводскими пресетами из `resources/demo/*.lux` (список — `resources/demo/manifest.json`, встраивается скриптом `scripts/embed_resources.py`);
- JSON-документы для `live/run`, `live/validate` и preset-ов выделяются по размеру тела запроса, большие эффекты (несколько КБ) сохраняются.

## Известные долги

- `frontend/test/mock-api.test.mjs` падает на шаге после имитации OTA-перезагрузки (mock отвечает 503) — тест не обновлён после доработки OTA UX;
- `npm test` использует `rm -rf` и работает только в Unix-окружении (CI); на Windows шаги запускаются вручную;
- native-тесты на Windows требуют `g++`; удобнее гонять их в WSL;
- `FastLED` зафиксирован на 3.7.8: версии 3.10+ не собираются с Arduino-ESP32 2.0.14.

## Ещё не реализовано

- production-grade OTA workflow end-to-end с проверяемой device-side safety моделью;
- пользовательские функции и более широкий DSL поверх текущих `rotation`/`blend`;
- углублённый content-sync UX: revert, diff, richer templates, history.

## Что имеет смысл делать дальше

Приоритетные следующие шаги:

1. Добить production-grade OTA path: checksum/boot safety/rollback strategy и реальная device validation.
2. Определить следующий DSL backlog после `rotation` и `blend`: нужны ли user functions, новые color ops или layer semantics.
3. Добавить product polish для content workflow: sync/revert/history/templates.

## Как читать этот статус правильно

Если тебе нужно быстро понять проект:

- README отвечает на вопрос «что это и как запустить»;
- [docs/DSL.md](DSL.md) отвечает на вопрос «какой тут язык эффектов»;
- этот файл отвечает на вопрос «что реально работает прямо сейчас»;
- [docs/ROADMAP.md](ROADMAP.md) отвечает на вопрос «что осталось и в каком порядке это делать».