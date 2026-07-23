
# COM Port Terminal

COM Port Terminal — это графическое приложение на C для работы с COM-портом в Windows.

Программа позволяет подключаться к последовательному порту, отправлять команды и просматривать входящие и исходящие данные в удобном формате.

## Возможности

- Подключение и отключение COM-порта
- Выбор скорости передачи данных
- Выбор формата передаваемых байт
- Отправка текстовых команд
- Поддержка escape-последовательностей
- Отображение входящих и исходящих данных
- Представление данных в HEX/ASCII формате
- Цветовая индикация сообщений
- Список часто используемых команд
- Сохранение и загрузка списка команд


## Технологии

* C
* GTK 3
* Glade
* WinAPI
* Windows Threads

## Структура проекта
```text
COM-Port-Terminal/
    ├── main.c
    ├── interface.glade
    └── transfer_8821072_1.ico
    ├── screenshots/
    |   ├── Connect-window.png
    |   ├── InputCmd-window.png
    |   ├── SelectBr-window.png
    |   ├── SelectFrm-window.png
    |   ├── SelectPort-window.png
    |   ├── SendData-window.png
    │   └── main-window.png
    └── README.md
```

## Требования
Для сборки проекта понадобится:
* Windows
* GCC из MinGW/MSYS2
* GTK 3
* Glade
* COM-порт или USB-UART адаптер

## Сборка
Установите зависимости через MSYS2:

`pacman -S mingw-w64-x86_64-gcc`

`pacman -S mingw-w64-x86_64-gtk3`

`pacman -S mingw-w64-x86_64-pkg-config`


## Соберите проект:

`set PATH=C:\msys64\ucrt64\bin;%PATH% for /f "delims=" %i in ('pkg-config --cflags --libs gtk+-3.0') do gcc main.c -o com-terminal.exe %i`

## Запуск

`./com-terminal.exe`

## Файл интерфейса должен находиться рядом с исполняемым файлом:

`interface.glade`

## Использование
1. Запустите программу.
   
   <img width="602" height="432" alt="main-window" src="screenshots/main-window.png"/>
2. Укажите номер COM-порта.
   
   <img width="602" height="432" alt="main-window" src="screenshots/SelectPort-window.png"/>
3. Выберите скорость передачи.
   
   <img width="602" height="432" alt="main-window" src="screenshots/SelectBr-window.png"/>
4. Выберите формат передаваемых байт.
   
   <img width="602" height="432" alt="main-window" src="screenshots/SelectFrm-window.png"/>
5. Нажмите Connect.
    
   <img width="602" height="432" alt="main-window" src="screenshots/Connect-window.png"/>
6. Введите команду.
    
   <img width="602" height="432" alt="main-window" src="screenshots/InputCmd-window.png"/>
7. Нажмите кнопку отправки.

   <img width="602" height="432" alt="main-window" src="screenshots/SendData-window.png"/>

## Формат команд
Поддерживаются escape-последовательности:

`\r` - Возврат каретки
`\n` - Перевод строки
`\t` - Табуляция
`\xHH` - HEX-байт


## Цветовая индикация
В окне вывода используется цветовая индикация:

![Синий](https://img.shields.io/badge/Синий-blue)  -  Системные сообщения, например открытие или закрытие порта

![Зелёный](https://img.shields.io/badge/Зелёный-green)  -  Отправленные данные

![Красный](https://img.shields.io/badge/Красный-red)  -  Принятые данные



## Работа со списком команд
Программа поддерживает список часто используемых команд.

Если введённая команда отсутствует в списке, она автоматически добавляется после отправки.

Команды можно сохранить в файл с расширением:

`.lst`

Также список можно загрузить из ранее сохранённого файла.

Пример файла команд:
```
AT\r\n
ATI\r\n
AT+GMR\r\n
\x01\x03\x00\x00\x00\x02
```
Чтобы быстро отправить команду из списка, достаточно активировать строку в списке двойным кликом мышки.

## Возможные ошибки
Если порт не открывается, проверьте:
* правильно ли указан номер COM-порта;
* не используется ли порт другой программой;
* подключено ли устройство;
* есть ли доступ к порту.
  
## Планы развития
* Автоматическое определение COM-портов
* Сохранение истории обмена
* Очистка окна вывода
* Настройка отображения HEX/ASCII
* Горячие клавиши
* Сохранение настроек



