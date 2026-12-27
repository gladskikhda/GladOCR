# 08. Значок приложения (кроссплатформенный)

> Английский оригинал: [docs/08-app-icon.md](08-app-icon.md)

Этот документ описывает, как предоставляется значок приложения GladOCR и как
подготовить/перегенерировать требуемые ресурсы для каждой операционной
системы.

## Статус

Значок **подключён** для всех трёх целевых ОС:

| ОС      | Что используется                         | Куда попадает                                                 |
| ------- | ---------------------------------------- | ------------------------------------------------------------- |
| Windows | `resources/icons/gladocr.ico`            | встроен как ресурс исполняемого файла (`gladocr.rc`)          |
| macOS   | `resources/icons/gladocr.icns`           | `.app/Contents/Resources/gladocr.icns` (+ `Info.plist`)       |
| Linux   | `resources/icons/hicolor/**/gladocr.png` | установка в тему значков freedesktop `hicolor` (+ `.desktop`) |

Каждая платформа также получает **значок окна/панели задач в рантайме** из
встроенных PNG нескольких размеров через `QGuiApplication::setWindowIcon()`
(см. `src/main.cpp`).

## Исходный ресурс

Авторитетный векторный источник — `resources/icons/app-icon.svg`. Все
растровые форматы генерируются из него. После добавления значка `xmlns` был
исправлен на стандартное пространство имён SVG (`http://www.w3.org/2000/svg`).

Сгенерированные растровые ресурсы (зафиксированы в репозитории, чтобы
сборке / CI не требовались инструменты-конвертеры):

- `resources/icons/gladocr-*.png` — RGBA PNG нескольких размеров для значка
  окна на Windows/Linux (16, 24, 32, 48, 64, 128, 256, 512, 1024; заполнение
  ~92% холста).
- `resources/icons/macos/gladocr-*.png` — RGBA PNG с полями под macOS HIG для
  значка окна/Dock в рантайме (16, 24, 32, 48, 64, 128, 256, 512, 1024;
  ~80,5% холста, как в `gladocr.icns`).
- `resources/icons/gladocr.ico` — значок Windows (сжатые PNG-записи, Vista+:
  16/20/24/32/40/48/64/96/128/256; заполнение ~90–92%).
- `resources/icons/gladocr.icns` — контейнер значков macOS (`TOC` + 1x/2x
  Retina PNG-записи: `ic07`–`ic10` для 128/256/512/1024 и `ic11`–`ic14` для
  32/64/256/512; поля macOS HIG, ~80,5%).
- `resources/icons/hicolor/<size>/apps/gladocr.png` — набор для темы значков
  freedesktop.

## Как применяется значок в рантайме

В `src/main.cpp` собирается `QIcon` — по одному файлу на размер — и
передаётся в `app.setWindowIcon(...)`. На macOS `setWindowIcon()` задаёт
значок Dock и перекрывает `Contents/Resources/gladocr.icns` даже внутри
`.app`-бандла, поэтому на macOS встраиваются и загружаются
`:/icons/macos/gladocr-*.png` (~80,5%: сквиркл 824×824 внутри холста
1024×1024, как у нативных иконок Apple в Dock). На Windows и Linux
встраиваются и загружаются `:/icons/gladocr-*.png` (~92%). PNG встроены через
ресурс `app_icons` в `src/CMakeLists.txt`.

## macOS

**Разработка (сборка по умолчанию).** Значок окна задаётся в рантайме.
Окна macOS обычно не рисуют значок в строке заголовка, поэтому при
разработке значок окна виден только там, куда Qt его выводит.

**Настоящий бандл .app (Dock + Finder).** Чтобы значок появился в Dock и
Finder, соберите приложение как бандл macOS с опцией
`GLADOCR_MACOS_APP_BUNDLE`:

```sh
cmake -S . -B build-bundle -G "Unix Makefiles" \
  -DCMAKE_PREFIX_PATH=~/Qt/6.10.3/macos \
  -DGLADOCR_MACOS_APP_BUNDLE=ON
cmake --build build-bundle -j 8
```

Результат — `build-bundle/bin/gladocr.app` с:

- `Contents/MacOS/gladocr`
- `Contents/Resources/gladocr.icns`
- `Contents/Info.plist`, содержащим `CFBundleIconFile` = `gladocr.icns`

Запускайте через `open build-bundle/bin/gladocr.app` (или `.../MacOS/gladocr`).

> Опция по умолчанию **выключена**, чтобы существующий рабочий процесс
> разработки `build/bin/gladocr` не менялся. Включайте её, только когда нужен
> распространяемый `.app`.

Для установщика (подписанный/нотаризованный `.dmg` — более поздний шаг
выпуска) запустите `macdeployqt`/`macdeployqt6` от Qt на `.app`; `.icns`
уже лежит в папке `Resources` бандла.

## Windows

Ico встраивается в исполняемый файл через Windows-ресурс `.rc`:

```
IDI_ICON1 ICON "gladocr.ico"
```

Когда `src/CMakeLists.txt` конфигурируется на `WIN32`, `gladocr.rc`
добавляется к исходникам цели, и компилятор ресурсов (`rc.exe` из MSVC
в наборе MSVC2022 64-bit) встраивает его. Explorer затем показывает значок
у `.exe`. (MinGW-альтернатива `windres` не используется: GladOCR собирает
Windows компилятором MSVC 2022 64-bit — ADR 54.) Если компилятор ресурсов
Windows не может разрешить `gladocr.ico` (некоторые сборки MSVC `rc`
разрешают относительный путь от рабочего каталога), замените `"gladocr.ico"`
в `gladocr.rc` на полный путь к `resources/icons/gladocr.ico`.

## Linux

Соединяются две части:

1. **Значок рантайма/лаунчера.** PNG из hicolor устанавливаются в тему
   значков freedesktop `hicolor`, чтобы GNOME/KDE и другие среды, запускающие
   приложения через `.desktop`, находили подходящий размер:

   ```cmake
   install(FILES resources/icons/hicolor/<size>/apps/gladocr.png
           DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/<size>/apps)
   ```

   а шаблон записи `.desktop` `resources/icons/gladocr.desktop.in`
   прогоняется через `configure_file` (с подстановкой `@GLADOCR_EXECUTABLE@`)
   в `${CMAKE_INSTALL_DATADIR}/applications/gladocr.desktop`.

2. **Ручная альтернатива.** Если вы не используете `cmake --install`,
   скопируйте те же файлы сами:

   ```sh
   install -d /usr/share/applications
   # for each size dir under resources/icons/hicolor:
   install resources/icons/hicolor/<size>/apps/gladocr.png \
       /usr/share/icons/hicolor/<size>/apps/
   ```

   Если значок freedesktop не подхватывается (например, потому что рабочий
   стол кэширует темы значков), положите `gladocr.png` рядом с бинарником
   или укажите в `Icon=` файла `gladocr.desktop` абсолютный путь к PNG.

## Перегенерация растровых ресурсов

Зафиксированные в репозитории ресурсы генерируются из
`resources/icons/app-icon.svg` скриптами в `tools/`:

- `tools/rasterize_icon/main.cpp` — крошечная Qt-программа, которая рендерит
  SVG в PNG через `QSvgRenderer` (QtSvg). Соберите/запустите её против
  установленных фреймворков Qt, чтобы получить файлы `icon-<N>.png`. Передайте
  `--scale 0.875`, чтобы отцентрировать сквиркл (~92%) в пропорциях macOS HIG
  (~80,5%) для Dock.
- `tools/make_ico.py` — собирает `gladocr.ico` из PNG-записей (Python stdlib).
- `tools/make_icns.py` — собирает `gladocr.icns` из PNG-записей (Python
  stdlib).

Они нужны, только когда меняется дизайн значка; в обычный `cmake --build`
они не входят (уже отрендеренные файлы PNG/ICO/ICNS зафиксированы в
репозитории).
