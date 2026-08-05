//---------------------------------------------------------------------------
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
//---------------------------------------------------------------------------
// Сигнатура начала JPEG-файла: байты FF D8.
// В little-endian виде читается как 0xD8FF.
#define SIGNATURE_JPEG_SOI 0xD8FFu

// Сигнатура локального заголовка файла ZIP.
#define SIGNATURE_ZIP_LOCAL 0x04034B50u

// Сигнатура записи Central Directory в ZIP.
#define SIGNATURE_ZIP_CENTRAL 0x02014B50u

// Сигнатура конца Central Directory в ZIP.
#define SIGNATURE_ZIP_EOCD 0x06054B50u

// Минимальный размер структуры End Of Central Directory.
#define EOCD_MIN_SIZE 22

// Максимальная длина комментария ZIP-архива.
#define EOCD_MAX_COMMENT 65535
//---------------------------------------------------------------------------
// Буфер для хранения содержимого файла в памяти.
typedef struct
{
    // Указатель на данные файла.
    unsigned char *Data;
    // Размер файла в байтах.
    long Size;
} FileBuffer;

// Устанавливаем выравнивание структур на 2 байта,
// чтобы поля соответствовали бинарному формату ZIP.
#pragma pack(push, 2)

// Структура записи файла в Central Directory ZIP-архива.
typedef struct
{
    // Обязательная сигнатура, равна 0x02014b50
    uint32_t Signature;
    // Версия для создания
    uint16_t VersionMadeBy;
    // Минимальная версия для распаковки
    uint16_t VersionToExtract;
    // Битовый флаг
    uint16_t GeneralPurposeBitFlag;
    // Метод сжатия (0 - без сжатия, 8 - deflate)
    uint16_t CompressionMethod;
    // Время модификации файла
    uint16_t ModificationTime;
    // Дата модификации файла
    uint16_t ModificationDate;
    // Контрольная сумма
    uint32_t Crc32;
    // Сжатый размер
    uint32_t CompressedSize;
    // Несжатый размер
    uint32_t UncompressedSize;
    // Длина название файла
    uint16_t FilenameLength;
    // Длина поля с дополнительными данными
    uint16_t ExtraFieldLength;
    // Длина комментариев к файлу
    uint16_t FileCommentLength;
    // Номер диска
    uint16_t DiskNumber;
    // Внутренние аттрибуты файла
    uint16_t InternalFileAttributes;
    // Внешние аттрибуты файла
    uint32_t ExternalFileAttributes;
    // Смещение до структуры LocalFileHeader
    uint32_t LocalFileHeaderOffset;
    // Имя файла (длиной FilenameLength)
    uint8_t *Filename;
    // Дополнительные данные (длиной ExtraFieldLength)
    uint8_t *ExtraField;
    // Комментарий к файла (длиной FileCommentLength)
    uint8_t *FileComment;
} CentralDirectoryFileHeader;

// Структура End Of Central Directory.
// По ней определяется расположение Central Directory в ZIP-архиве.
typedef struct
{
    // Обязательная сигнатура, равна 0x06054b50
    uint32_t Signature;
    // Номер диска
    uint16_t DiskNumber;
    // Номер диска, где находится начало Central Directory
    uint16_t StartDiskNumber;
    // Количество записей в Central Directory в текущем диске
    uint16_t NumberCentralDirectoryRecord;
    // Всего записей в Central Directory
    uint16_t TotalCentralDirectoryRecord;
    // Размер Central Directory
    uint32_t SizeOfCentralDirectory;
    // Смещение Central Directory
    uint32_t CentralDirectoryOffset;
    // Длина комментария
    uint16_t CommentLength;
    // Комментарий (длиной CommentLength)
    uint8_t *Comment;
} EOCD;

// Возвращаем стандартное выравнивание структур.
#pragma pack(pop)
//---------------------------------------------------------------------------
// Функция загружает файл в память.
int LoadFile(char *FileName, FileBuffer *Buf);

// Функция освобождает память, выделенную под файл.
void FreeBuf(FileBuffer *Buf);

// Функция ищет указанную 32-битную сигнатуру в массиве байтов.
long FindSignature(unsigned char *pData, long Size, uint32_t Signature);

// Функция ищет структуру End Of Central Directory в конце ZIP-данных.
unsigned char *FindEocd(unsigned char *pData, long Size);

// Функция проверяет, является ли файл JPEG.
int IsJpeg(FileBuffer *Buf);

// Функция проверяет, является ли файл ZIP.
int IsZip(FileBuffer *Buf);

// Функция выводит список файлов из ZIP-архива.
int OutputZipFileList(unsigned char *pData, long Size, long Offset);
//---------------------------------------------------------------------------
int main(int argc, char **argv)
{
    // Буфер для хранения входного файла.
    FileBuffer Buf = {NULL, 0};

    // Позиция найденной ZIP-сигнатуры внутри JPEG-файла.
    long Pos = 0;

    // Код результата загрузки файла.
    int Err = 0;

    // Указатель на структуру EOCD.
    EOCD *pEOCD;

    // Проверяем, что пользователь передал имя входного файла.
    if (argc != 2)
    {
        printf("Usage: %s <input_file>\n", argv[0]);
        return EXIT_FAILURE;
    }

    // Загружаем входной файл в память.
    Err = LoadFile(argv[1], &Buf);

    // Проверяем результат загрузки файла.
    if (Err != 1)
    {
        // Не удалось открыть или прочитать файл.
        if (Err == 0)
            printf("Error: failed to read file\n");
        // Файл пустой или его размер некорректен.
        else if (Err == -1)
            printf("Error: the file size is zero\n");
        // Не удалось выделить память под файл.
        else if (Err == -2)
            printf("Error: memory allocation\n");
        // Ошибка чтения файла.
        else if (Err == -3)
            printf("File read error\n");
        return EXIT_FAILURE;
    }

    // Если файл начинается как обычный ZIP-архив.
    if (IsZip(&Buf))
    {
        // Пытаемся вывести список файлов из ZIP с нулевого смещения.
        if (!OutputZipFileList(Buf.Data, Buf.Size, 0))
        {
            printf("Error: invalid ZIP archive\n");
            FreeBuf(&Buf);
            return EXIT_FAILURE;
        }
    }
    // Если файл является JPEG, проверяем наличие встроенного ZIP-архива.
    else if (IsJpeg(&Buf))
    {
        // Ищем сигнатуру локального заголовка ZIP внутри JPEG-файла.
        Pos = FindSignature(Buf.Data, Buf.Size, SIGNATURE_ZIP_LOCAL);

        // Если ZIP-сигнатура найдена.
        if (Pos >= 0)
        {
            // Пытаемся вывести список файлов из ZIP, найденного внутри JPEG.
            if (OutputZipFileList(Buf.Data, Buf.Size, Pos))
            {
                FreeBuf(&Buf);
                return EXIT_SUCCESS;
            }
        }

        // ZIP-архив внутри JPEG не найден или не распознан.
        printf("JPEG file without embedded ZIP archive\n");
    }
    else
        // Файл не является ни обычным ZIP, ни JPEG со встроенным ZIP.
        printf("File is neither ZIP nor JPEG with embedded ZIP\n");

    // Освобождаем память, занятую содержимым файла.
    FreeBuf(&Buf);

    return EXIT_SUCCESS;
}
//---------------------------------------------------------------------------
// Функция читает 16-битное значение из массива байтов.
uint16_t GetUint16(unsigned char *pByte)
{
    return *((uint16_t *)pByte);
}
//---------------------------------------------------------------------------
// Функция читает 32-битное значение из массива байтов.
uint32_t GetUint32(unsigned char *pByte)
{
    return *((uint32_t *)pByte);
}
//---------------------------------------------------------------------------
// Функция загружает файл целиком в память.
// Возвращает:
//  1  - файл успешно загружен;
//  0  - файл не удалось открыть;
// -1  - размер файла меньше или равен нулю;
// -2  - ошибка выделения памяти;
// -3  - ошибка чтения файла.
int LoadFile(char *FileName, FileBuffer *Buf)
{
    int ret = 0;
    FILE *pFile;

    do
    {
        // Открываем файл на чтение в бинарном режиме.
        pFile = fopen(FileName, "rb");

        // Если файл не открылся, выходим с кодом ret = 0.
        if (!pFile)
            break;

        // Переходим в конец файла, чтобы определить его размер.
        fseek(pFile, 0, SEEK_END);

        // Получаем текущую позицию, равную размеру файла.
        Buf->Size = ftell(pFile);

        // Проверяем, что файл не пустой.
        if (Buf->Size <= 0)
        {
            ret = -1;
            break;
        }

        // Возвращаем указатель чтения в начало файла.
        fseek(pFile, 0, SEEK_SET);

        // Выделяем память под весь файл.
        Buf->Data = (unsigned char *)malloc(Buf->Size);

        // Проверяем успешность выделения памяти.
        if (!Buf->Data)
        {
            ret = -2;
            break;
        }

        // Читаем весь файл в выделенный буфер.
        if (fread(Buf->Data, 1, Buf->Size, pFile) != Buf->Size)
        {
            ret = -3;
            FreeBuf(Buf);
            break;
        }

        // Файл успешно загружен.
        ret = 1;
    } while (0);

    // Закрываем файл, если он был открыт.
    if (pFile)
        fclose(pFile);

    return ret;
}
//---------------------------------------------------------------------------
// Функция освобождает буфер файла и сбрасывает его поля.
void FreeBuf(FileBuffer *Buf)
{
    free(Buf->Data);
    Buf->Data = NULL;
    Buf->Size = 0;
}
//---------------------------------------------------------------------------

// Функция ищет 32-битную сигнатуру в переданном буфере.
// Возвращает смещение найденной сигнатуры или -1, если сигнатура не найдена.
long FindSignature(unsigned char *pData, long Size, uint32_t Signature)
{
    long i, ret = -1;

    // Последовательно проверяем каждую позицию буфера.
    for (i = 0; i < Size - 4; i++)
    {
        // Сравниваем 4 байта по текущему смещению с искомой сигнатурой.
        if (GetUint32(pData + i) == Signature)
        {
            ret = i;
            break;
        }
    }

    return ret;
}
//---------------------------------------------------------------------------

// Функция ищет структуру EOCD в конце ZIP-данных.
// EOCD может содержать комментарий, поэтому поиск выполняется не только
// по последним 22 байтам, а в пределах максимально допустимого комментария.
unsigned char *FindEocd(unsigned char *pData, long Size)
{
    // Максимальная область поиска EOCD от конца файла.
    long MaxScan = EOCD_MAX_COMMENT + EOCD_MIN_SIZE;

    // Начальная позиция поиска.
    long Start = (Size > MaxScan) ? Size - MaxScan : 0;

    long i;

    // Идём с конца данных к началу допустимой области поиска.
    for (i = (long)Size - EOCD_MIN_SIZE; i >= (long)Start; --i)
    {
        // Проверяем сигнатуру EOCD.
        if (GetUint32(pData + i) == SIGNATURE_ZIP_EOCD)
            return (unsigned char *)pData + i;
    }

    // EOCD не найден.
    return 0;
}
//---------------------------------------------------------------------------

// Функция выводит список файлов из ZIP-архива.
// Offset позволяет обрабатывать ZIP, который начинается не с начала файла,
// например если архив встроен внутрь JPEG.
int OutputZipFileList(unsigned char *pData, long Size, long Offset)
{
    int ret = 0;
    EOCD *pEOCD;
    char *FileName;
    CentralDirectoryFileHeader *pCentralDirectoryFileHeader;
    uint16_t i;

    // Проверяем, что по указанному смещению можно прочитать хотя бы сигнатуру.
    if (Offset + 4 > Size)
        return ret;

    // Ищем End Of Central Directory относительно начала ZIP-данных.
    pEOCD = (EOCD *)FindEocd(pData + Offset, Size - Offset);

    // Если EOCD не найден, архив считается некорректным.
    if (!pEOCD)
        return ret;

    // Выводим количество файлов, указанное в EOCD.
    printf("Number of files: %d\n", pEOCD->TotalCentralDirectoryRecord);
    printf("Files in archive:\n");

    // Получаем указатель на начало Central Directory.
    pCentralDirectoryFileHeader =
        (CentralDirectoryFileHeader *)(pData + Offset + pEOCD->CentralDirectoryOffset);

    // Проходим по всем записям Central Directory.
    for (i = 0; i < pEOCD->TotalCentralDirectoryRecord; i++)
    {
        // Проверяем сигнатуру текущей записи Central Directory.
        if (pCentralDirectoryFileHeader->Signature != SIGNATURE_ZIP_CENTRAL)
            break;

        // Если у файла есть имя, выводим его.
        if (pCentralDirectoryFileHeader->FilenameLength > 0)
        {
            // Выделяем память под имя файла и завершающий нулевой символ.
            FileName = (unsigned char *)malloc(pCentralDirectoryFileHeader->FilenameLength + 1);

            // Проверяем успешность выделения памяти.
            if (!FileName)
            {
                printf("Error: memory allocation\n");
                ret = -2;
                break;
            }

            // Копируем имя файла из записи Central Directory.
            memcpy(FileName, &pCentralDirectoryFileHeader->Filename,
                   pCentralDirectoryFileHeader->FilenameLength);

            // Добавляем завершающий нулевой символ для печати как C-строки.
            FileName[pCentralDirectoryFileHeader->FilenameLength] = 0;

            // Выводим имя файла.
            printf("%s\n", FileName);

            // Освобождаем временную память под имя файла.
            free(FileName);

            // Отмечаем, что хотя бы один файл был успешно выведен.
            ret = 1;
        }
    }

    return ret;
}
//---------------------------------------------------------------------------

// Функция проверяет, начинается ли файл с JPEG SOI-сигнатуры.
int IsJpeg(FileBuffer *Buf)
{
    int ret = 0;

    // JPEG-файл должен иметь минимум 2 байта и начинаться с FF D8.
    if (Buf->Size >= 2 && GetUint16(Buf->Data) == SIGNATURE_JPEG_SOI)
        ret = 1;

    return ret;
}
//---------------------------------------------------------------------------

// Функция проверяет, начинается ли файл с ZIP local file header.
int IsZip(FileBuffer *Buf)
{
    int ret = 0;

    // ZIP-файл должен иметь минимум 4 байта и начинаться с сигнатуры PK\x03\x04.
    if (Buf->Size >= 4 && GetUint32(Buf->Data) == SIGNATURE_ZIP_LOCAL)
        ret = 1;

    return ret;
}
//---------------------------------------------------------------------------