// melonDS platform layer for Duolume. File, thread and synchronisation wrappers follow melonDS's own Qt frontend
// (src/frontend/qt_sdl/Platform.cpp, Copyright 2016-2026 melonDS team, GPLv3 or later).
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QMutex>
#include <QSemaphore>
#include <QString>
#include <QTemporaryFile>
#include <QThread>
#include <SDL_loadso.h>
#include "Platform.h"
#include "SPI_Firmware.h"
#include "EmuSession.h"
#include "PlatformHost.h"

namespace duo { void platformAnchor() {} }
static QElapsedTimer& sysTimer() { static QElapsedTimer t = [] { QElapsedTimer x; x.start(); return x; }(); return t; }

namespace melonDS::Platform
{

void SignalStop(StopReason, void* u) { if (u) ((duo::EmuSession*)u)->onStop(); }

static QIODevice::OpenMode GetQMode(FileMode mode)
{
    QIODevice::OpenMode qmode = QIODevice::OpenModeFlag::NotOpen;
    if (mode & FileMode::Read)
        qmode |= QIODevice::OpenModeFlag::ReadOnly;
    if (mode & FileMode::Write)
        qmode |= QIODevice::OpenModeFlag::WriteOnly;
    if (mode & FileMode::Append)
        qmode |= QIODevice::OpenModeFlag::Append;

    if ((mode & FileMode::Write) && !(mode & FileMode::Preserve))
        qmode |= QIODevice::OpenModeFlag::Truncate;

    if (mode & FileMode::NoCreate)
        qmode |= QIODevice::OpenModeFlag::ExistingOnly;

    if (mode & FileMode::Text)
        qmode |= QIODevice::OpenModeFlag::Text;

    return qmode;
}

constexpr char AccessMode(FileMode mode, bool file_exists)
{
    if (mode & FileMode::Append)
        return  'a';

    if (!(mode & FileMode::Write))
        // If we're only opening the file for reading...
        return 'r';

    if (mode & (FileMode::NoCreate))
        // If we're not allowed to create a new file...
        return 'r'; // Open in "r+" mode (IsExtended will add the "+")

    if ((mode & FileMode::Preserve) && file_exists)
        // If we're not allowed to overwrite a file that already exists...
        return 'r'; // Open in "r+" mode (IsExtended will add the "+")

    return 'w';
}

constexpr bool IsExtended(FileMode mode)
{
    // fopen's "+" flag always opens the file for read/write
    return (mode & FileMode::ReadWrite) == FileMode::ReadWrite;
}

static std::string GetModeString(FileMode mode, bool file_exists)
{
    std::string modeString;

    modeString += AccessMode(mode, file_exists);

    if (IsExtended(mode))
        modeString += '+';

    if (!(mode & FileMode::Text))
        modeString += 'b';

    return modeString;
}

FileHandle* OpenFile(const std::string& path, FileMode mode)
{
    if ((mode & (FileMode::ReadWrite | FileMode::Append)) == FileMode::None)
    { // If we aren't reading or writing, then we can't open the file
        Log(LogLevel::Error, "Attempted to open \"%s\" in neither read nor write mode (FileMode 0x%x)\n", path.c_str(), mode);
        return nullptr;
    }

    QString qpath{QString::fromStdString(path)};
    QFile* qfile = new QFile(qpath);

    QIODevice::OpenMode qmode = GetQMode(mode);
    std::string modeString = GetModeString(mode, QFile::exists(qpath));

    if (qfile->open(qmode))
    {
        Log(LogLevel::Debug, "Opened \"%s\" with FileMode 0x%x (effective mode \"%s\")\n", path.c_str(), mode, modeString.c_str());
        return reinterpret_cast<FileHandle *>(qfile);
    }
    delete qfile;
    Log(LogLevel::Warn, "Failed to open \"%s\" with FileMode 0x%x (effective mode \"%s\")\n", path.c_str(), mode, modeString.c_str());
    return nullptr;
}

std::string GetLocalFilePath(const std::string& filename)
{
    QString qpath = QString::fromStdString(filename);
    QDir dir(qpath);
    QString fullpath;

    if (dir.isAbsolute())
    {
        // If it's an absolute path, just open that.
        fullpath = qpath;
    }
    else
    {
        fullpath = QDir::tempPath() + "/duolume/" + qpath;
    }

    return fullpath.toStdString();
}

FileHandle* OpenLocalFile(const std::string& path, FileMode mode)
{
    return OpenFile(GetLocalFilePath(path), mode);
}

bool CloseFile(FileHandle* file)
{
    QFile* qfile = reinterpret_cast<QFile*>(file);
    qfile->close();
    delete qfile;
    return true;
}

bool IsEndOfFile(FileHandle* file)
{
    return reinterpret_cast<QFile*>(file)->atEnd();
}

bool FileReadLine(char* str, int count, FileHandle* file)
{
    return reinterpret_cast<QFile*>(file)->readLine(str, count);
}

bool FileExists(const std::string& name)
{
    return QFile::exists(QString::fromStdString(name));
}

bool LocalFileExists(const std::string& name)
{
    return QFile::exists(QString::fromStdString(GetLocalFilePath(name)));
}

bool CheckFileWritable(const std::string& filepath)
{
    FileHandle* file = Platform::OpenFile(filepath.c_str(), FileMode::Read);

    if (file)
    {
        // if the file exists, check if it can be opened for writing.
        Platform::CloseFile(file);
        file = Platform::OpenFile(filepath.c_str(), FileMode::Append);
        if (file)
        {
            Platform::CloseFile(file);
            return true;
        }
        else return false;
    }
    else
    {
        // if the file does not exist, create a temporary file to check, to avoid creating an empty file.
        if (QTemporaryFile(filepath.c_str()).open())
        {
            return true;
        }
        else return false;
    }
}

bool CheckLocalFileWritable(const std::string& name)
{
    FileHandle* file = Platform::OpenLocalFile(name.c_str(), FileMode::Append);
    if (file)
    {
        Platform::CloseFile(file);
        return true;
    }
    else return false;
}

bool FileSeek(FileHandle* file, s64 offset, FileSeekOrigin origin)
{
    QFile* qfile = reinterpret_cast<QFile*>(file);

    if (origin == FileSeekOrigin::Current)
        offset += qfile->pos();
    else if (origin == FileSeekOrigin::End)
        offset += qfile->size();

    return qfile->seek(offset);
}

void FileRewind(FileHandle* file)
{
    reinterpret_cast<QFile*>(file)->seek(0);
}

u64 FilePosition(FileHandle* file)
{
    return reinterpret_cast<QFile*>(file)->pos();
}

u64 FileRead(void* data, u64 size, u64 count, FileHandle* file)
{
    qint64 read = reinterpret_cast<QFile*>(file)->read(static_cast<char*>(data), size * count);

    if (read > 0) read /= (qint64) size;
    return read;
}

bool FileFlush(FileHandle* file)
{
    return reinterpret_cast<QFile*>(file)->flush();
}

u64 FileWrite(const void* data, u64 size, u64 count, FileHandle* file)
{
    qint64 written = reinterpret_cast<QFile*>(file)->write(static_cast<const char*>(data), size * count);

    if (written > 0) written /= (qint64) size;
    return written;
}

u64 FileWriteFormatted(FileHandle* file, const char* fmt, ...)
{
    if (fmt == nullptr)
        return 0;

    va_list args;
    va_start(args, fmt);
    const QByteArray formatted = QString::vasprintf(fmt, args).toUtf8();
    reinterpret_cast<QFile*>(file)->write(formatted);
    va_end(args);
    return formatted.size();
}

u64 FileLength(FileHandle* file)
{
    return reinterpret_cast<QFile*>(file)->size();
}

void Log(LogLevel level, const char* fmt, ...)
{
    if (!fmt || level < LogLevel::Warn) return;
    va_list args; va_start(args, fmt); vfprintf(stderr, fmt, args); va_end(args);
}

Thread* Thread_Create(std::function<void()> func)
{
    QThread* t = QThread::create(func);
    t->start();
    return (Thread*) t;
}

void Thread_Free(Thread* thread)
{
    QThread* t = (QThread*) thread;
    t->terminate();
    delete t;
}

void Thread_Wait(Thread* thread)
{
    ((QThread*) thread)->wait();
}

Semaphore* Semaphore_Create()
{
    return (Semaphore*)new QSemaphore();
}

void Semaphore_Free(Semaphore* sema)
{
    delete (QSemaphore*) sema;
}

void Semaphore_Reset(Semaphore* sema)
{
    QSemaphore* s = (QSemaphore*) sema;

    s->acquire(s->available());
}

void Semaphore_Wait(Semaphore* sema)
{
    ((QSemaphore*) sema)->acquire();
}

bool Semaphore_TryWait(Semaphore* sema, int timeout_ms)
{
    if (!timeout_ms)
        return ((QSemaphore*)sema)->tryAcquire(1);

    return ((QSemaphore*)sema)->tryAcquire(1, timeout_ms);
}

void Semaphore_Post(Semaphore* sema, int count)
{
    ((QSemaphore*) sema)->release(count);
}

Mutex* Mutex_Create()
{
    return (Mutex*)new QMutex();
}

void Mutex_Free(Mutex* mutex)
{
    delete (QMutex*) mutex;
}

void Mutex_Lock(Mutex* mutex)
{
    ((QMutex*) mutex)->lock();
}

void Mutex_Unlock(Mutex* mutex)
{
    ((QMutex*) mutex)->unlock();
}

bool Mutex_TryLock(Mutex* mutex)
{
    return ((QMutex*) mutex)->try_lock();
}

void Sleep(u64 usecs)
{
    QThread::usleep(usecs);
}

u64 GetMSCount()
{
    return sysTimer().elapsed();
}

u64 GetUSCount()
{
    return sysTimer().nsecsElapsed() / 1000;
}


void WriteNDSSave(const u8* d, u32 len, u32, u32, void* u) { if (u) ((duo::EmuSession*)u)->onSaveWrite(d, len); }
void WriteGBASave(const u8* d, u32 len, u32 at, u32 n, void* u) { if (u) ((duo::EmuSession*)u)->onGbaSaveWrite(d, len, at, n); }
void WriteFirmware(const Firmware&, u32, u32, void*) {}
void WriteDateTime(int, int, int, int, int, int, void*) {}

void MP_Begin(void*) {}
void MP_End(void*) {}
int MP_SendPacket(u8*, int, u64, void*) { return 0; }
int MP_RecvPacket(u8*, u64*, void*) { return 0; }
int MP_SendCmd(u8*, int, u64, void*) { return 0; }
int MP_SendReply(u8*, int, u64, u16, void*) { return 0; }
int MP_SendAck(u8*, int, u64, void*) { return 0; }
int MP_RecvHostPacket(u8*, u64*, void*) { return 0; }
u16 MP_RecvReplies(u8*, u64, u16, void*) { return 0; }
int Net_SendPacket(u8*, int, void*) { return 0; }
int Net_RecvPacket(u8*, void*) { return 0; }
void Camera_Start(int, void*) {}
void Camera_Stop(int, void*) {}
void Camera_CaptureFrame(int, u32* f, int w, int h, bool yuv, void*) { for (int i = 0; i < (yuv ? w * h / 2 : w * h); i++) f[i] = yuv ? 0x80008000 : 0xFF000000; }
void Mic_Start(void*) {}
void Mic_Stop(void*) {}
// One sample per call keeps melonDS's own buffer empty between samples. That buffer is not part of a savestate, so replays and seeking stay exact.
// At the end of its ring melonDS asks for 1 and then at once for the remaining 1535 of the same refill; that second call gets nothing.
int Mic_ReadInput(s16* d, int n, void* u) { return n > 0 && u && ((duo::EmuSession*)u)->micSample(d, n) ? 1 : 0; }
struct AACDecoder {};
AACDecoder* AAC_Init() { return nullptr; }
void AAC_DeInit(AACDecoder*) {}
bool AAC_Configure(AACDecoder*, int, int) { return false; }
bool AAC_DecodeFrame(AACDecoder*, const void*, int, void* o, int n) { memset(o, 0, n); return false; }
bool Addon_KeyDown(KeyType, void*) { return false; }
// The pak kicks once per change of its register, and melonDS stops before every start. The session turns the kicks of a frame into one signal.
void Addon_RumbleStart(u32, void* u) { if (u) ((duo::EmuSession*)u)->onRumblePak(); }
void Addon_RumbleStop(void*) {}
float Addon_MotionQuery(MotionQueryType, void*) { return 0; }

DynamicLibrary* DynamicLibrary_Load(const char* lib)
{
    return (DynamicLibrary*) SDL_LoadObject(lib);
}

void DynamicLibrary_Unload(DynamicLibrary* lib)
{
    SDL_UnloadObject(lib);
}

void* DynamicLibrary_LoadFunction(DynamicLibrary* lib, const char* name)
{
    return SDL_LoadFunction(lib, name);
}

}
