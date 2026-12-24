// The GBA slot (slot 2) of the DS: which card every DS game gets, the GBA game files that are known, and their saves. QML name: `GbaSlot`.
#pragma once
#include <QMutex>
#include <QObject>
#include <QUrl>
#include <QVariantMap>
#include <functional>
#include <map>
#include <vector>
#include "../core/GbaCard.h"
namespace duo {
class SessionController;
class GbaSlot : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList games READ games NOTIFY changed)      // known GBA games: {id, title, code, file, missing}
    Q_PROPERTY(int revision READ revision NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)           // why the last addGame / importSave failed, "" = it did not
public:
    GbaSlot(const QString& dataDir, SessionController* session, QObject* parent = nullptr);
    std::function<QString(const QString& rom)> gameKey;           // what a choice is stored under: the ID of the DS game, or its path for homebrew
    // rom = path of the DS game. {kind, id, name, title, code, file, missing, warning, save, hasSave, saveText, running, inserted, pending}
    Q_INVOKABLE QVariantMap card(const QString& rom) const;
    Q_INVOKABLE bool choose(const QString& rom, int kind, const QString& id = QString());   // kinds of GbaCard. id: one of `games`; "" = the one used before
    Q_INVOKABLE bool addGame(const QString& rom, const QUrl& file);                         // .gba, or a .zip / .7z with one; becomes the card of this DS game
    Q_INVOKABLE bool importSave(const QString& rom, const QUrl& file);                      // for the chosen GBA game
    QVariantList games() const; int revision() const { return rev_; } QString error() const { return error_; }
    GbaCard cardFor(const QString& rom) const;                    // what the next start inserts
    bool find(GbaCard& card, std::string* err) const;             // completes a card known by kind and checksum (from a clip). Any thread
signals:
    void changed(); void notice(QString text);
private:
    struct Game { GbaRomInfo info; QString path; };
    struct Choice { int kind = 0; quint32 crc = 0; };
    const Game* game(quint32 crc) const; QString savePath(const Game&) const; Choice choice(const QString& rom) const;
    bool fail(const QString& text); void done(const QString& text); void load(); void store() const;
    QString dir_, error_; SessionController* session_; std::vector<Game> games_; std::map<QString, Choice> slots_; int rev_ = 0; mutable QRecursiveMutex mx_;
};
}
