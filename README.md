# DAG_Scheduler — планировщик задач с графом зависимостей

Header-only библиотека на C++20 для построения и выполнения графа вычислений (DAG): задачи связываются через futures, выполняются лениво, последовательно или параллельно. В качестве демонстрации — клиент-серверное приложение, рекомендующее места отдыха рядом с вами с учётом текущей погоды.

## Библиотека `scheduler/`

```cpp
NScheduler::TTaskScheduler scheduler;

auto a = scheduler.Add([] { return 10; });
auto b = scheduler.Add([](const int& x) { return x * 2; },
                       a.GetFutureResult<const int&>());
auto c = scheduler.Add([](const int& x) { return x * 3; },
                       a.GetFutureResult<const int&>());
auto d = scheduler.Add([](int x, int y) { return x + y; },
                       b.GetFutureResult<int>(),
                       c.GetFutureResult<int>());

scheduler.ExecuteAll();            // или ExecuteAllAsync(4)
int result = d.GetResultSync<int>(); // 50
```

Возможности:
- **`Add(func, args...)`** — задачи с любым числом аргументов: лямбды, свободные функции, указатели на методы класса (первым аргументом передаётся объект)
- **`TFuture<T>` / `TFuture<const T&>`** — связывание результата одной задачи с аргументом другой без вычисления: по значению (перемещение, строго один `Get()`, повторный вызов бросает исключение) или по константной ссылке (любое число обращений)
- **Ленивость** — `GetResultSync<T>` вычисляет только транзитивные зависимости запрошенной задачи
- **`Apply(func)`** — цепочки преобразований результата
- **`ExecuteAll()`** — топологическая сортировка и последовательное выполнение
- **`ExecuteAllAsync(n)`** — параллельное выполнение на собственном пуле потоков; независимые ветки графа считаются одновременно
- Обнаружение циклов в графе, сохранение и проброс исключений из задач потребителям результата

Под капотом: type erasure (`ITaskNode` / `TTaskNodeImpl`), perfect forwarding, variadic templates, собственная реализация index sequence. Из стандартной библиотеки используются только контейнеры и умные указатели.

## Демо-приложение

### `userver/` — HTTP-бэкенд

Сервер на [userver](https://userver.tech) с ручкой `GET /recommend`. Внутри обработчика через TTaskScheduler собирается граф:

```
геолокация по IP ──┬──> погода ──────┬──> фильтр по погоде ──> расстояния, топ-10
                   └──> места рядом ─┘
```

Погода и поиск мест зависят только от координат — при асинхронном выполнении идут параллельно. Внешние API: [ip-api.com](http://ip-api.com) (геолокация), [Open-Meteo](https://open-meteo.com) (погода), [Overpass API](https://overpass-api.de) (музеи, кафе, кино и т. п. из OpenStreetMap). В дождь и метель парки и прочий outdoor из выдачи исключаются.

### `qt/` — десктопный клиент

GUI на Qt6 Widgets: карточки с текущей погодой, таблица рекомендованных мест с категориями, адресами и расстояниями, статус выполнения графа. Ходит в бэкенд через `QNetworkAccessManager`.

## Тесты

GoogleTest, `scheduler/tests/`: базовые сценарии, ленивость вычислений, move/ref-семантика futures, цепочки и ромбовидные зависимости, вызов методов классов, проброс исключений, параллельное выполнение (включая проверку реального параллелизма по времени).

## Стек

| Компонент | Технологии |
|---|---|
| Библиотека | C++20, STL (контейнеры, умные указатели) |
| Бэкенд | userver, nlohmann/json |
| GUI | Qt6 (Widgets, Network) |
| Тесты | GoogleTest 1.15.2 |
| Сборка | CMake 3.20+, FetchContent |

## Сборка и запуск

Для бэкенда нужен userver, склонированный в `$HOME/userver`; для GUI — Qt6.

```bash
# только библиотека + тесты
cmake -B build -DBUILD_BACKEND=OFF -DBUILD_GUI=OFF
cmake --build build
ctest --test-dir build

# всё сразу
cmake -B build
cmake --build build

./build/userver/recommender_backend --config userver/configs/static_config.yaml
./build/qt/recommender_gui   # обращается к localhost:8080
```

Проверка бэкенда без GUI:

```bash
curl http://localhost:8080/recommend
```

## Структура

```
├── scheduler/
│   ├── include/scheduler/   # future.hpp, task.hpp, task_scheduler.hpp,
│   │                        # thread_pool.hpp, traits.hpp
│   └── tests/               # scheduler_test.cpp
├── userver/
│   ├── src/main.cpp         # бэкенд рекомендаций
│   └── configs/static_config.yaml
└── qt/
    └── src/                 # main.cpp, main_window.{hpp,cpp},
                             # api_client.{hpp,cpp}
```
