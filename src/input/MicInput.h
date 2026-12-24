// The DS microphone: a hold-to-blow key (generated noise), a looping sound file, or the PC microphone. QML name: `Mic`.
// The PC microphone is opened only while it is the chosen source AND a game is running or the Sound page is open; it is closed otherwise.
#pragma once
#include "../core/EmuSession.h"
#include "../shared/Settings.h"
#include <QObject>
#include <QString>
#include <QTimer>
#include <QUrl>
#include <atomic>
#include <mutex>
#include <vector>
namespace duo {
class MicInput : public QObject {
    Q_OBJECT
    Q_PROPERTY(double level READ level NOTIFY levelChanged)             // 0..1 peak of what the DS microphone hears now
    Q_PROPERTY(bool live READ live NOTIFY statusChanged)                // the PC microphone is open
    Q_PROPERTY(QString error READ error NOTIFY statusChanged)
    Q_PROPERTY(QString fileInfo READ fileInfo NOTIFY statusChanged)     // name and length of the loaded sound file
    Q_PROPERTY(bool preview READ preview WRITE setPreview NOTIFY previewChanged)   // a page with the level meter is visible
public:
    static constexpr double kRate = 33513982.0 / 704, kPerFrame = 560190.0 / 704;    // samples the DS takes per second and per frame
    explicit MicInput(QObject* parent = nullptr);
    ~MicInput() override;
    void setSettings(const Settings& s);
    void setGameRunning(bool on);
    void fill(InputFrame& in, bool blow);                               // emulation thread, once per frame
    double level() const; bool live() const { return dev_ != 0; } QString error() const { return error_; } QString fileInfo() const { return info_; }
    bool preview() const { return preview_; } void setPreview(bool on);
    Q_INVOKABLE void chooseFile(const QUrl& url);                       // emits fileChosen(path) when it can be used
    Q_INVOKABLE void restart();                                         // plays the sound file from its start
signals:
    void levelChanged(); void statusChanged(); void previewChanged(); void fileChosen(const QString& path); void notice(const QString& text);
private:
    static bool readWav(const QString& path, std::vector<int16_t>& out, QString* err);
    static void capture(void* self, unsigned char* data, int bytes);
    void update(); void closeDevice(); void next(InputFrame& in, bool blow);
    mutable std::mutex m_; std::vector<int16_t> wav_, ring_; size_t wavPos_ = 0; double carry_ = 0; bool primed_ = false;   // guarded by m_
    int source_ = 0; double gain_ = 1; uint32_t seed_ = 0x2545F491;                                                        // guarded by m_
    std::atomic<float> peak_{0}; std::atomic<int64_t> lastFrame_{0};
    QString path_, error_, info_; unsigned dev_ = 0; void* cvt_ = nullptr; bool game_ = false, preview_ = false; double shown_ = 0; QTimer timer_;
};
}
