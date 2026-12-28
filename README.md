# Проекты на STM32
### Синусный инвертор 12-220в
[Схема](sin_inverter_f103/schematic.jpg)

FreeRTOS. SPWM. Адаптивный регулятор. USART телеметрия.

[Proteus проект + исходники C/C++](sin_inverter_f103/)

[Видео](https://youtu.be/VcZfx_x_jNg)

---
### Логирование значений 4 каналов АЦП на SD карту
[Схема](sd_card_logger_f103/schematic.jpg)

FreeRTOS. Сигналы : синус, прямоугольник, трапеция, random.

[Скрипт на python](sd_card_logger_f103/plot.py) для вывода графиков из лога.

Запуск:
```
python plot.py
```
Требуемые библиотеки
```
pip install pandas matplotlib
```
[Пример осциллограммы сигналов](sd_card_logger_f103/Figure_1.jpeg) 

[Proteus проект + исходники C/C++](sd_card_logger_f103/)

[Видео](https://youtu.be/m0VYQh49aXs)
---
### Чтение текстового файла с SD карты и вывод на TFT-дисплей
[Схема](sd_card_reader_f103/schematic.jpg)

FreeRTOS. ILI9341. Меню. Выбор файла. Светодиод состояния.

[Proteus проект + исходники C/C++](sd_card_reader_f103/)

[Видео](https://youtu.be/CdlczaJTZwM)
---
### Чтение датчиков по modbus
[Схема](modbus_sensor_f103/schematic.jpg)

FreeRTOS. Чтение по modbus 2-х датчиков температуры и влажности RS-WS-N01-8-T и 2-х датчиков освещённости DFRobot SEN0644. 

Показания с временной меткой выводятся в UART. 

В коде "зашит" 3-й датчик температуры, но "в железе" отсутствует. Для теста устойчивости системы. 

Выключатель для SENS1 так же для теста.


[Proteus проект + исходники C/C++](modbus_sensor_f103/)

[Видео](https://youtu.be/DTQunT6dJEk)
---