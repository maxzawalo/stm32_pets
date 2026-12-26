#pip install pandas matplotlib

import os
import pandas as pd
import matplotlib.pyplot as plt

def select_csv_file():
    files = sorted([f for f in os.listdir('.') if f.lower().endswith('.csv')])
    if not files:
        print("В текущей папке не найдено ни одного CSV-файла.")
        return None
    
    print("Найденные CSV-файлы:")
    for idx, file in enumerate(files, 1):
        print(f"  {idx}. {file}")
        
    while True:
        choice = input(f"\nВыберите номер файла (1-{len(files)}) [по умолчанию 1]: ").strip()
        if not choice:
            return files[0]
        if choice.isdigit() and 1 <= int(choice) <= len(files):
            return files[int(choice) - 1]
        print("Неверный ввод. Попробуйте снова.")

def plot_oscilloscope(file_path):
    # Читаем файл с автоопределением разделителя (';' или ',')
    df = pd.read_csv(file_path, sep=None, engine='python')
    df.columns = df.columns.str.strip()

    # Убираем пустые столбцы (если в конце строк CSV стоит лишний разделитель)
    df = df.dropna(axis=1, how='all')

    # Определяем ось X (ищем столбец со временем, иначе берём порядковый номер строки)
    time_cols = [c for c in df.columns if c.lower() in ('time', 'timestamp', 'время', 't')]
    if time_cols:
        x_col = time_cols[0]
        x_labels = df[x_col].astype(str)
        data_cols = [c for c in df.columns if c != x_col]
    else:
        x_labels = df.index.astype(str)
        data_cols = list(df.columns)

    num_channels = len(data_cols)
    if num_channels == 0:
        print("В файле не найдены столбцы с данными.")
        return

    # Палитра осциллографа Proteus (A — жёлтый, B — синий, C — красный, D — зелёный + доп. цвета)
    colors = ['#ffff00', '#1e90ff', '#ff3333', '#33ff33', '#ff00ff', '#00ffff', '#ffa500', '#ffffff']
    channel_letters = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ'

    plt.style.use('dark_background')
    fig, axes = plt.subplots(
        nrows=num_channels, ncols=1,
        figsize=(14, 2.5 * num_channels),
        sharex=True
    )
    
    # Если в файле всего 1 столбец с данными, приводим axes к списку
    if num_channels == 1:
        axes = [axes]

    fig.patch.set_facecolor('#111611')

    for i, col in enumerate(data_cols):
        ax = axes[i]
        ax.set_facecolor('#0b140b')
        color = colors[i % len(colors)]
        letter = channel_letters[i] if i < len(channel_letters) else str(i + 1)

        # Преобразуем значения в числа на случай текстовых артефактов
        y_data = pd.to_numeric(df[col], errors='coerce')
        ax.plot(df.index, y_data, color=color, linewidth=1.6)

        # Диапазон 0–4095 с шагом сетки 1024
        ax.set_ylim(0, 4095)
        ax.set_yticks([0, 1024, 2048, 3072, 4095])
        ax.grid(True, color='#233b23', linestyle='-', linewidth=0.8)

        ax.set_ylabel('АЦП', fontsize=10)
        ax.set_title(f'Канал {letter}: {col}', loc='left', fontsize=11, color=color, pad=6)

    # Настраиваем подписи времени по оси X только на самом нижнем графике
    step = max(1, len(df) // 15)
    axes[-1].set_xticks(df.index[::step])
    axes[-1].set_xticklabels(x_labels.iloc[::step], rotation=45, ha='right')
    axes[-1].set_xlabel('Время' if time_cols else 'Отсчёты', fontsize=11)

    fig.suptitle(f'Осциллограмма сигналов — {file_path}', fontsize=14, y=0.995)
    plt.tight_layout()
    plt.show()

if __name__ == '__main__':
    selected_file = select_csv_file()
    if selected_file:
        print(f"Построение графиков для {selected_file}...")
        plot_oscilloscope(selected_file)
