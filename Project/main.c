#include <gtk-3.0/gtk/gtk.h>
#include <stdio.h>
#include <windows.h>

// Указатели на основные элементы интерфейса, загруженные из файла Glade.
static GtkWidget *Window;
static GtkWidget *ComPortNum;
static GtkWidget *ComPortBaudRate;
static GtkWidget *ComPortFormat;
static GtkWidget *ConnectButton;
static GtkWidget *OutputData;
static GtkWidget *SendButton;
static GtkWidget *OpenListSendData;
static GtkWidget *SaveListSendData;
static GtkWidget *DeleteListSendData;
static GtkWidget *ListSendData;
static GtkWidget *RichText;

// Данные, связанные с открытым COM-портом и событием остановки потока чтения.
typedef struct
{
    HANDLE pCom;
    HANDLE pStopEvent;
} TComData;

// Структура для передачи текста и цвета в основной GTK-поток.
typedef struct
{
    char *text;
    char *color;
} TViewRichText;

// Глобальная структура состояния COM-порта.
TComData ComData = {NULL};

// Дескриптор потока чтения данных из COM-порта.
HANDLE hThread = NULL;

// Управление доступностью верхней части формы с настройками COM-порта.
void SetActiveUpSection(gboolean enable);

// Управление доступностью нижней части формы с отправкой и списком команд.
void SetActiveDownSection(gboolean enable);

// Очистка всех строк в GtkListBox.
void ListBoxClear(GtkWidget *pListBox);

// Добавление строки в GtkListBox.
void ListBoxAddText(GtkWidget *pListBox, const char *pStr);

// Поиск строки в GtkListBox, возвращает индекс найденной строки или -1.
int GetListboxRowCount(GtkWidget *pListBox, const char *pStr);

// Удаление строки GtkListBox по индексу.
void DeleteListBoxByIndex(GtkListBox *listbox, gint index);

// Вывод информационного сообщения пользователю.
void ShowMessage(GtkWindow *pParent, const char *pStr);

// Форматирование бинарных данных в строку для отображения в TextView.
void FormatToViewData(char *pOutStr, char *pInData, int LenData);

// Добавление цветного текста в RichText.
void AddRichText(const char *text, const char *color);

// Открытие и настройка COM-порта.
int OpenPort(char *pPort, char *pBaudRate, char *pFormat, char *pErr);

// Закрытие COM-порта и остановка потока чтения.
void ClosePort(void);

// Отправка данных в COM-порт.
int SendData(char *pStr, int Len);

// Преобразование escape-последовательностей в реальные байты.
int FormatStr(char *pInStr, char *pOutStr);

// Поток чтения данных из COM-порта.
DWORD WINAPI ComReadThread(LPVOID param);

// Обработчик показа главного окна.
G_MODULE_EXPORT void on_MainWindow_show(GtkWidget *widget, gpointer data)
{
    // загружаем настройки
}

// Обработчик закрытия главного окна.
G_MODULE_EXPORT void on_MainWindow_destroy(GtkWidget *widget, gpointer data)
{
    // Если поток чтения запущен, корректно закрываем COM-порт перед выходом.
    if (hThread != NULL)
        ClosePort();

    // Завершаем главный цикл GTK.
    gtk_main_quit();
}

// Обработчик кнопки подключения/отключения COM-порта.
G_MODULE_EXPORT void on_ConnectButton_clicked(GtkButton *button, gpointer data)
{
    // подключаемся к порту
    char *pStrPort, *pStrBaudRate, *pStrFormat, StrError[32];

    // Если порт ещё не открыт, пробуем открыть его с выбранными параметрами.
    if (ComData.pCom == NULL)
    {
        // Получаем номер порта, скорость и формат из элементов интерфейса.
        pStrPort = (char *)gtk_entry_get_text(GTK_ENTRY(ComPortNum));
        pStrBaudRate = gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(ComPortBaudRate));
        pStrFormat = gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(ComPortFormat));

        // Открываем порт и при успехе переключаем интерфейс в режим работы.
        if (OpenPort(pStrPort, pStrBaudRate, pStrFormat, StrError) == 1)
        {
            gtk_button_set_label(GTK_BUTTON(ConnectButton), "Disconnect");
            AddRichText("-------------- Open port --------------\r\n", "blue");
            SetActiveDownSection(TRUE);
            SetActiveUpSection(FALSE);
        }
        else
        {
            // При ошибке выводим сообщение и сбрасываем состояние порта.
            ShowMessage(GTK_WINDOW(Window), StrError);
            ComData.pCom = NULL;
        }
    }
    else
    {
        // Если порт уже открыт, закрываем его.
        if (hThread != NULL)
        {
            ClosePort();
            AddRichText("-------------- Close port --------------\r\n", "blue");
        }

        // Возвращаем интерфейс в режим настройки порта.
        gtk_button_set_label(GTK_BUTTON(ConnectButton), "Connect");
        SetActiveDownSection(FALSE);
        SetActiveUpSection(TRUE);
    }
}

// Обработчик кнопки отправки данных.
G_MODULE_EXPORT void on_SendButton_clicked(GtkButton *button, gpointer data)
{
    int LenData;
    char SendStr[300], PrintStr[1024], *poi;

    // Получаем текст из поля ввода команды.
    const char *OutputDataText = gtk_entry_get_text(GTK_ENTRY(OutputData));

    // Если такой команды ещё нет в списке, добавляем её.
    if (GetListboxRowCount(ListSendData, OutputDataText) == -1)
        ListBoxAddText(ListSendData, OutputDataText);

    // Отправляем данные только если COM-порт открыт.
    if (ComData.pCom)
    {
        // Копируем строку отправки и преобразуем escape-последовательности.
        strncpy(SendStr, OutputDataText, sizeof(SendStr) - 3);
        LenData = FormatStr(SendStr, SendStr);
        poi = SendStr;

        // Выводим отправляемые данные в RichText блоками до 16 байт.
        while (LenData > 0)
        {
            if (LenData >= 16)
            {
                FormatToViewData(PrintStr, poi, 16);
                LenData -= 16;
                poi += 16;
            }
            else
            {
                FormatToViewData(PrintStr, poi, LenData);
                LenData = 0;
            }

            AddRichText(PrintStr, "green");
        }

        // Отправляем подготовленную строку в COM-порт.
        SendData(SendStr, strlen(SendStr));
    }
}

// Обработчик кнопки сохранения списка команд в файл.
G_MODULE_EXPORT void on_SaveListSendData_clicked(GtkButton *button, gpointer data)
{
    GtkWidget *SaveDialog;
    GtkFileFilter *Filter;
    gint Result;
    char *FileName;
    FILE *pFile;
    GList *Children;
    GList *Item;

    // Создаём диалог сохранения файла.
    SaveDialog = gtk_file_chooser_dialog_new(
        "Сохранить список команд",
        GTK_WINDOW(Window),
        GTK_FILE_CHOOSER_ACTION_SAVE,
        "_Cancel",
        GTK_RESPONSE_CANCEL,
        "_Save",
        GTK_RESPONSE_ACCEPT,
        NULL
    );

    // Включаем подтверждение перезаписи существующего файла.
    gtk_file_chooser_set_do_overwrite_confirmation(
        GTK_FILE_CHOOSER(SaveDialog),
        TRUE
    );

    // Задаём имя файла по умолчанию.
    gtk_file_chooser_set_current_name(
        GTK_FILE_CHOOSER(SaveDialog),
        "commands.lst"
    );

    // Добавляем фильтр для файлов списка команд.
    Filter = gtk_file_filter_new();
    gtk_file_filter_set_name(Filter, "List command");
    gtk_file_filter_add_pattern(Filter, "*.lst");
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(SaveDialog), Filter);

    // Запускаем модальный диалог.
    Result = gtk_dialog_run(GTK_DIALOG(SaveDialog));

    // Если пользователь подтвердил сохранение, записываем список команд в файл.
    if (Result == GTK_RESPONSE_ACCEPT)
    {
        FileName = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(SaveDialog));

        pFile = fopen(FileName, "w");

        if (pFile == NULL)
        {
            // Если файл создать не удалось, показываем ошибку и освобождаем ресурсы.
            ShowMessage(GTK_WINDOW(Window), "Ошибка создания файла");
            g_free(FileName);
            gtk_widget_destroy(SaveDialog);
            return;
        }

        // Получаем все строки из ListSendData.
        Children = gtk_container_get_children(GTK_CONTAINER(ListSendData));

        // Последовательно сохраняем текст каждой строки в файл.
        for (Item = Children; Item != NULL; Item = Item->next)
        {
            GtkWidget *Row;
            GtkWidget *Child;
            const gchar *Text;

            Row = GTK_WIDGET(Item->data);
            Child = gtk_bin_get_child(GTK_BIN(Row));

            if (GTK_IS_LABEL(Child))
            {
                Text = gtk_label_get_text(GTK_LABEL(Child));
                fprintf(pFile, "%s\n", Text);
            }
        }

        // Освобождаем список дочерних элементов и закрываем файл.
        g_list_free(Children);
        fclose(pFile);
        g_free(FileName);
    }

    // Закрываем диалог сохранения.
    gtk_widget_destroy(SaveDialog);

}

// Обработчик кнопки открытия списка команд из файла.
G_MODULE_EXPORT void on_OpenListSendData_clicked(GtkButton *button, gpointer data)
{
    GtkWidget *OpenDalog;
    GtkFileFilter *Filter;
    gint Result;
    char *FileName;
    FILE *pFile;
    char *poi, Str[512];

    // Создаём диалог выбора файла.
    OpenDalog = gtk_file_chooser_dialog_new(
        "Открыть список команд",
        GTK_WINDOW(Window),
        GTK_FILE_CHOOSER_ACTION_OPEN,
        "_Cancel",
        GTK_RESPONSE_CANCEL,
        "_Open",
        GTK_RESPONSE_ACCEPT,
        NULL
    );

    // Добавляем фильтр для файлов списка команд.
    Filter = gtk_file_filter_new();
    gtk_file_filter_set_name(Filter, "List command");
    gtk_file_filter_add_pattern(Filter, "*.lst");
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(OpenDalog), Filter);

    // Запускаем модальный диалог.
    Result = gtk_dialog_run(GTK_DIALOG(OpenDalog));

    // Если пользователь выбрал файл, загружаем команды в ListBox.
    if (Result == GTK_RESPONSE_ACCEPT)
    {
        FileName = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(OpenDalog));

        pFile = fopen(FileName, "r");

        if (pFile == NULL)
        {
            // При ошибке открытия файла показываем сообщение и выходим.
            ShowMessage(GTK_WINDOW(Window), "Ошибка открытия файла");
            g_free(FileName);
            gtk_widget_destroy(OpenDalog);
            return;
        }

        // Перед загрузкой нового файла очищаем текущий список.
        ListBoxClear(ListSendData);

        // Читаем файл построчно до конца файла.
        while (1)
        {
            fgets(Str, sizeof(Str) - 1, pFile);

            if (feof(pFile))
                break;

            // Удаляем символ перевода строки в конце строки.
            poi = strchr(Str, '\n');

            if (poi)
                *poi = 0;

            // Непустые строки добавляем в список команд.
            if (strlen(Str) > 0)
                ListBoxAddText(ListSendData, Str);
        }

        fclose(pFile);
        g_free(FileName);
    }

    // Закрываем диалог открытия.
    gtk_widget_destroy(OpenDalog);
}

// Обработчик кнопки удаления выбранной команды из списка.
G_MODULE_EXPORT void on_DeleteListSendData_clicked(GtkButton *button, gpointer data)
{
    GtkListBoxRow *row;

    // Получаем выбранную строку списка.
    row = gtk_list_box_get_selected_row(GTK_LIST_BOX(ListSendData));

    // Если строка выбрана, удаляем её из контейнера.
    if (row != NULL)
        gtk_container_remove(GTK_CONTAINER(ListSendData), GTK_WIDGET(row));
}

// Обработчик двойного щелчка/активации строки списка команд.
G_MODULE_EXPORT void on_ListSendData_row_activated(GtkListBox *box, GtkListBoxRow *row, gpointer user_data)
{
    // Получаем текст из выбранной строки и переносим его в поле ввода.
    GtkWidget *child = gtk_bin_get_child(GTK_BIN(row));
    const gchar *text = gtk_label_get_text(GTK_LABEL(child));

    gtk_entry_set_text(GTK_ENTRY(OutputData), text);

    // Сразу отправляем выбранную команду.
    on_SendButton_clicked(NULL, user_data);
}

// Точка входа в программу.
int main(int argc, char *argv[])
{
    GtkBuilder *Builder;

    // Инициализация GTK.
    gtk_init(&argc, &argv);

    // Загрузка интерфейса из файла Glade.
    Builder = gtk_builder_new_from_file("interface.glade");
    gtk_builder_connect_signals(Builder, NULL);

    // Получение указателей на виджеты интерфейса по их id из Glade.
    Window = GTK_WIDGET(gtk_builder_get_object(Builder, "MainWindow"));
    ComPortNum = GTK_WIDGET(gtk_builder_get_object(Builder, "ComPortNum"));
    ComPortBaudRate = GTK_WIDGET(gtk_builder_get_object(Builder, "ComPortBaudRate"));
    ComPortFormat = GTK_WIDGET(gtk_builder_get_object(Builder, "ComPortFormat"));
    ConnectButton = GTK_WIDGET(gtk_builder_get_object(Builder, "ConnectButton"));
    OutputData = GTK_WIDGET(gtk_builder_get_object(Builder, "OutputData"));
    SendButton = GTK_WIDGET(gtk_builder_get_object(Builder, "SendButton"));
    OpenListSendData = GTK_WIDGET(gtk_builder_get_object(Builder, "OpenListSendData"));
    SaveListSendData = GTK_WIDGET(gtk_builder_get_object(Builder, "SaveListSendData"));
    DeleteListSendData = GTK_WIDGET(gtk_builder_get_object(Builder, "DeleteListSendData"));
    ListSendData = GTK_WIDGET(gtk_builder_get_object(Builder, "ListSendData"));
    RichText = GTK_WIDGET(gtk_builder_get_object(Builder, "RichText"));
    gtk_builder_connect_signals(Builder, NULL);

    // Освобождаем Builder после получения всех виджетов.
    g_object_unref(Builder);

    // Нижняя часть формы изначально отключена до открытия COM-порта.
    SetActiveDownSection(FALSE);

    // Показываем главное окно и все дочерние элементы.
    gtk_widget_show_all(Window);

    // Запускаем главный цикл GTK.
    gtk_main();

    return 0;
}

// Добавление новой текстовой строки в GtkListBox.
void ListBoxAddText(GtkWidget *pListBox, const char *pStr)
{
    GtkWidget *label;

    // Создаём метку с текстом команды.
    label = gtk_label_new(pStr);

    // Выравниваем текст по левому краю.
    gtk_widget_set_halign(label, GTK_ALIGN_START);

    // Добавляем метку новой строкой в список.
    gtk_list_box_insert(GTK_LIST_BOX(pListBox), label, -1);

    // Обновляем отображение списка.
    gtk_widget_show_all(pListBox);
}

// Очистка всех строк GtkListBox.
void ListBoxClear(GtkWidget *pListBox)
{
    GList *Children;
    GList *Item;

    // Получаем список всех дочерних элементов ListBox.
    Children = gtk_container_get_children(GTK_CONTAINER(pListBox));

    // Удаляем каждый элемент из контейнера.
    for (Item = Children; Item != NULL; Item = Item->next)
    {
        gtk_container_remove(GTK_CONTAINER(pListBox), GTK_WIDGET(Item->data));
    }

    // Освобождаем список указателей.
    g_list_free(Children);
}

// Поиск строки в GtkListBox по тексту.
int GetListboxRowCount(GtkWidget *pListBox, const char *pStr)
{
    GList *Сhildren, *Item;
    int index = 0;

    // Получаем все элементы списка.
    Сhildren = gtk_container_get_children(GTK_CONTAINER(pListBox));

    // Перебираем строки списка и сравниваем текст.
    for (Item = Сhildren; Item != NULL; Item = Item->next)
    {
        GtkWidget *row;
        GtkWidget *child;
        const gchar *text;

        row = GTK_WIDGET(Item->data);
        child = gtk_bin_get_child(GTK_BIN(row));

        // Проверяем, что дочерний элемент строки является меткой.
        if (GTK_IS_LABEL(child))
        {
            text = gtk_label_get_text(GTK_LABEL(child));

            // Если текст совпал, возвращаем индекс строки.
            if (g_strcmp0(text, pStr) == 0)
            {
                g_list_free(Сhildren);
                return index;
            }
        }

        index++;
    }

    // Если строка не найдена, возвращаем -1.
    g_list_free(Сhildren);
    return -1;
}

// Добавление текста в GtkTextView с указанным цветом.
void AddRichText(const char *text, const char *color)
{
    GtkTextBuffer *buffer;
    GtkTextIter end;
    GtkTextTag *tag;
    GtkTextMark *mark;

    // Получаем буфер текстового виджета.
    buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(RichText));

    // Создаём тег цвета текста.
    tag = gtk_text_buffer_create_tag(buffer, NULL, "foreground", color, NULL);

    // Вставляем текст в конец буфера с заданным тегом.
    gtk_text_buffer_get_end_iter(buffer, &end);
    gtk_text_buffer_insert_with_tags(buffer, &end, text, -1, tag, NULL);

    // Прокручиваем TextView к последней добавленной строке.
    gtk_text_buffer_get_end_iter(buffer, &end);
    mark = gtk_text_buffer_create_mark(buffer, NULL, &end, FALSE);
    gtk_text_view_scroll_to_mark(GTK_TEXT_VIEW(RichText), mark, 0.0, TRUE, 0.0, 1.0);
    gtk_text_buffer_delete_mark(buffer, mark);
}

// Включение или отключение верхней секции настроек COM-порта.
void SetActiveUpSection(gboolean enable)
{
    gtk_widget_set_sensitive(ComPortNum, enable);
    gtk_widget_set_sensitive(ComPortBaudRate, enable);
    gtk_widget_set_sensitive(ComPortFormat, enable);
}

// Включение или отключение нижней секции отправки команд.
void SetActiveDownSection(gboolean enable)
{
    gtk_widget_set_sensitive(OutputData, enable);
    gtk_widget_set_sensitive(SendButton, enable);
    gtk_widget_set_sensitive(ListSendData, enable);
    gtk_widget_set_sensitive(SaveListSendData, enable);
    gtk_widget_set_sensitive(OpenListSendData, enable);
    gtk_widget_set_sensitive(DeleteListSendData, enable);
}

// Вывод простого информационного диалога.
void ShowMessage(GtkWindow *pParent, const char *pStr)
{
    GtkWidget *pDialog;

    // Создаём модальное окно сообщения.
    pDialog = gtk_message_dialog_new(pParent, GTK_DIALOG_MODAL, GTK_MESSAGE_INFO, GTK_BUTTONS_OK, "%s", pStr);

    // Показываем диалог и ждём нажатия кнопки.
    gtk_dialog_run(GTK_DIALOG(pDialog));

    // Уничтожаем диалог после закрытия.
    gtk_widget_destroy(pDialog);
}

// Открытие COM-порта, настройка параметров и запуск потока чтения.
int OpenPort(char *pPort, char *pBaudRate, char *pFormat, char *pErr)
{
    DWORD threadId;
    DCB dcb;
    COMMTIMEOUTS timeouts;
    char StrFullComPort[24];

    // Формируем полный путь к COM-порту для WinAPI.
    sprintf(StrFullComPort, "\\\\.\\COM%s", pPort);

    // Открываем COM-порт на чтение и запись.
    ComData.pCom = CreateFileA(StrFullComPort, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);

    if (ComData.pCom == INVALID_HANDLE_VALUE)
    {
        // Если порт открыть не удалось, возвращаем ошибку.
        sprintf(pErr, "Ошибка открытия COM-порта\n");
        return 0;
    }

    // Очищаем структуру DCB и заполняем её текущими настройками порта.
    SecureZeroMemory(&dcb, sizeof(dcb));
    dcb.DCBlength = sizeof(dcb);

    if (!GetCommState(ComData.pCom, &dcb))
    {
        // Если не удалось получить настройки, закрываем порт.
        sprintf(pErr, "Ошибка GetCommState\n");
        CloseHandle(ComData.pCom);
        return 0;
    }

    // Настраиваем скорость, размер байта, чётность и стоп-биты.
    dcb.BaudRate = atol(pBaudRate);
    dcb.ByteSize = pFormat[0] == '8' ? 8 : 7;
    dcb.Parity = pFormat[1] == 'n' ? NOPARITY : pFormat[1] == 'o' ? ODDPARITY : EVENPARITY;
    dcb.StopBits = pFormat[2] == '1' ? ONESTOPBIT : TWOSTOPBITS;

    // Применяем настройки COM-порта.
    if (!SetCommState(ComData.pCom, &dcb))
    {
        sprintf(pErr, "Ошибка SetCommState\n");
        CloseHandle(ComData.pCom);
        return 0;
    }

    // Настраиваем таймауты чтения и записи.
    SecureZeroMemory(&timeouts, sizeof(timeouts));

    timeouts.ReadIntervalTimeout = 50;
    timeouts.ReadTotalTimeoutConstant = 50;
    timeouts.ReadTotalTimeoutMultiplier = 10;
    timeouts.WriteTotalTimeoutConstant = 50;
    timeouts.WriteTotalTimeoutMultiplier = 10;

    if (!SetCommTimeouts(ComData.pCom, &timeouts))
    {
        sprintf(pErr, "Ошибка SetCommTimeouts\n");
        CloseHandle(ComData.pCom);
        return 0;
    }

    // Создаём событие для остановки потока чтения.
    ComData.pStopEvent = CreateEventA(NULL, TRUE, FALSE, NULL);

    if (ComData.pStopEvent == NULL)
    {
        sprintf(pErr, "Ошибка CreateEvent\n");
        CloseHandle(ComData.pCom);
        return 0;
    }

    // Запускаем поток чтения данных из COM-порта.
    hThread = CreateThread(NULL, 0, ComReadThread, &ComData, 0, &threadId);

    if (hThread == NULL)
    {
        // Если поток создать не удалось, освобождаем уже созданные ресурсы.
        sprintf(pErr, "Ошибка CreateThread\n");
        CloseHandle(ComData.pStopEvent);
        CloseHandle(ComData.pCom);
        return 0;
    }

    return 1;
}

// Закрытие COM-порта и остановка рабочего потока.
void ClosePort(void)
{
    // Сообщаем потоку чтения, что нужно завершиться.
    SetEvent(ComData.pStopEvent);

    // Ожидаем завершения потока чтения.
    WaitForSingleObject(hThread, INFINITE);

    // Закрываем дескрипторы потока, события и COM-порта.
    CloseHandle(hThread);
    hThread = NULL;
    CloseHandle(ComData.pStopEvent);
    CloseHandle(ComData.pCom);

    // Сбрасываем состояние COM-порта.
    ComData.pCom = NULL;
}

// Idle-функция GTK для безопасного добавления текста из основного потока.
gboolean AddRichTextIdle(gpointer data)
{
    TViewRichText *msg = (TViewRichText *)data;

    // Добавляем текст в RichText.
    AddRichText(msg->text, msg->color);

    // Освобождаем память, выделенную для сообщения.
    g_free(msg->text);
    g_free(msg->color);
    g_free(msg);

    // Возвращаем FALSE, чтобы idle-функция выполнилась один раз.
    return FALSE;
}

// Передача текста из фонового потока в основной GTK-поток.
void PrintData(const char *text, const char *color)
{
    TViewRichText *pViewRichText;

    // Выделяем память под структуру сообщения.
    pViewRichText = g_malloc(sizeof(TViewRichText));

    // Копируем текст и цвет, чтобы они были доступны после выхода из функции.
    pViewRichText->text = g_strdup(text);
    pViewRichText->color = g_strdup(color);

    // Планируем выполнение AddRichTextIdle в главном GTK-потоке.
    g_idle_add(AddRichTextIdle, pViewRichText);
}

// Форматирование массива байт в строку вида: время, HEX-байты, ASCII-представление.
void FormatToViewData(char *pOutStr, char *pInData, int LenData)
{
    int LenOut, SizeData = LenData;
    SYSTEMTIME st;

    // Получаем текущее системное время для метки в начале строки.
    GetLocalTime(&st);

    // Записываем временную метку.
    LenOut = sprintf(pOutStr, "[%02d:%02d:%02d.%03d]  ", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);

    // Формируем HEX-представление до 16 байт.
    for (int i = 0; i < 16; i++)
    {
        if (SizeData > 0)
            LenOut += sprintf(pOutStr + LenOut, "%02X ", pInData[i]);
        else
            LenOut += sprintf(pOutStr + LenOut, "   ");

        SizeData--;
    }

    // Разделитель между HEX-частью и текстовой частью.
    LenOut += sprintf(pOutStr + LenOut, "| ");
    SizeData = LenData;

    // Формируем ASCII-представление данных.
    for (int i = 0; i < 16 && SizeData > 0; i++)
    {
        if ((unsigned char)pInData[i] < 0x21 || (unsigned char)pInData[i] == 0xff)
            pOutStr[LenOut++] = '.';
        else
            pOutStr[LenOut++] = pInData[i];

        SizeData--;
    }

    // Завершаем строку переводом строки.
    sprintf(pOutStr + LenOut, "\r\n");
}

// Отправка массива байт в открытый COM-порт.
int SendData(char *pStr, int Len)
{
    DWORD bytesWritten;
    BOOL result;
    int ret = 1;

    // Выполняем запись только если COM-порт открыт.
    if (ComData.pCom)
    {
        result = WriteFile(ComData.pCom, pStr, Len, &bytesWritten, NULL);

        if (!result)
            ret = 0;
    }

    return ret;
}

// Рабочий поток чтения данных из COM-порта.
DWORD WINAPI ComReadThread(LPVOID param)
{
    TComData *data = (TComData *)param;
    char ReadBuffer[16], FormatBuffer[256];
    DWORD bytesRead;
    DWORD waitResult;
    BOOL result;

    // Цикл чтения выполняется до установки события остановки.
    while (1)
    {
        // Проверяем, не поступил ли сигнал завершения потока.
        waitResult = WaitForSingleObject(data->pStopEvent, 0);

        if (waitResult == WAIT_OBJECT_0)
        {
            break;
        }

        // Пытаемся прочитать данные из COM-порта.
        result = ReadFile(data->pCom, ReadBuffer, sizeof(ReadBuffer), &bytesRead, NULL);

        // Если данные прочитаны, форматируем их и отправляем на вывод в RichText.
        if (result && bytesRead > 0)
        {
            FormatToViewData(FormatBuffer, ReadBuffer, bytesRead);
            PrintData(FormatBuffer, "red");
        }
        else
        {
            // Небольшая пауза, чтобы поток не занимал процессор вхолостую.
            Sleep(1);
        }
    }

    return 0;
}

// Преобразование двух HEX-символов в один байт.
unsigned char HexToChr(char *str)
{
    int i;
    unsigned char chr = 0;

    // Обрабатываем два символа шестнадцатеричного числа.
    for (i = 0; i < 2; i++)
    {
        chr <<= 4;

        if (str[i] >= '0' && str[i] <= '9')
            chr |= str[i] - '0';
        else if (str[i] >= 'A' && str[i] <= 'F')
            chr |= str[i] - 'A' + 10;
        else if (str[i] >= 'a' && str[i] <= 'f')
            chr |= str[i] - 'a' + 10;
    }

    return chr;
}

// Преобразование строки с escape-последовательностями в набор байт для отправки.
int FormatStr(char *pInStr, char *pOutStr)
{
    char Chr, *Start;

    // Запоминаем начало выходного буфера для вычисления длины результата.
    Start = pOutStr;

    // Последовательно читаем входную строку.
    while (1)
    {
        Chr = *pInStr++;

        if (!Chr)
            break;

        // Обычные символы копируем без изменений.
        if (Chr != '\\')
        {
            *pOutStr++ = Chr;
            continue;
        }

        // После обратного слеша читаем управляющий символ.
        Chr = *pInStr++;

        if (!Chr)
            break;

        // Обрабатываем поддерживаемые escape-последовательности.
        switch (Chr)
        {
        case 'r':
            *pOutStr++ = 0x0d;
            break;

        case 'n':
            *pOutStr++ = 0x0a;
            break;

        case 't':
            *pOutStr++ = 0x09;
            break;

        case 'x':
            *pOutStr++ = HexToChr(pInStr);
            pInStr += 2;
            break;

        default:
            *pOutStr++ = Chr;
            break;
        }
    }

    // Возвращаем количество сформированных байт.
    return (int)(pOutStr - Start);
}