// Minimal typed replacement for QSignalSpy (the application does not depend on QtTest).
#pragma once
#include <QList>
#include <QObject>
#include <QVariant>
class SignalLog {
public:
    template <class O, class... A> SignalLog(O* o, void (O::*sig)(A...)) { QObject::connect(o, sig, o, [this](A... a) { l_.append(QVariantList{ QVariant::fromValue(a)... }); }); }
    qsizetype count() const { return l_.size(); } void clear() { l_.clear(); }
    const QVariantList& operator[](qsizetype i) const { static const QVariantList none(6); return i < l_.size() ? l_[i] : none; }
    const QVariantList& last() const { return (*this)[l_.size() - 1]; }
private: QList<QVariantList> l_;
};
