// QML `States`: melonDS-compatible save states with thumbnails, stored in <dataDir>/states/<gamecode>/.
#pragma once
#include <QAbstractListModel>
#include <QDateTime>
#include <QUrl>
#include <vector>
namespace duo {
class SessionController;
class StatesModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
    Q_PROPERTY(bool hasResume READ hasResume NOTIFY changed)
    Q_PROPERTY(QString resumeThumb READ resumeThumb NOTIFY changed)    // picture URL, empty when there is none
    Q_PROPERTY(QDateTime resumeTime READ resumeTime NOTIFY changed)
public:
    enum { SlotRole = Qt::UserRole + 1, NameRole, TimeRole, ThumbRole, PathRole, CompatibleRole };
    explicit StatesModel(SessionController* s, QObject* parent = nullptr);
    int rowCount(const QModelIndex& = {}) const override; QVariant data(const QModelIndex&, int) const override; QHash<int, QByteArray> roleNames() const override;
    int count() const { return (int)rows_.size(); } bool canUndo() const { return !undo_.isEmpty(); } bool hasResume() const; QString resumeThumb() const; QDateTime resumeTime() const;
    Q_INVOKABLE void save(const QString& name);
    Q_INVOKABLE void saveSlot(int n);
    Q_INVOKABLE void loadSlot(int n);
    Q_INVOKABLE void load(int index);
    Q_INVOKABLE void remove(int index);
    Q_INVOKABLE void importState(const QUrl& url);
    Q_INVOKABLE void exportState(int index, const QUrl& url);
    Q_INVOKABLE void undoLoad();
    Q_INVOKABLE void saveResume();
    Q_INVOKABLE void loadResume();
    Q_INVOKABLE void refresh();
signals:
    void notice(const QString& text); void changed();
private:
    struct Row { int slot = 0; QString name, path, thumb; QDateTime time; bool compatible = true; };
    bool write(const QString& path, const QString& name, bool quiet = false); bool loadFile(const QString& path, const QString& label);
    SessionController* s_; std::vector<Row> rows_; QByteArray undo_;
    void picture(const QString& path, uint64_t gen, uint64_t from, int tries);   // an imported state has no picture: takes one after its first load
};
}
