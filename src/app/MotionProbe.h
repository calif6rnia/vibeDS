#pragma once
#include <QString>
#include <QVariantMap>
#include "../core/EmuSession.h"
#include "../profile/ProfileRuntime.h"
namespace duo {
// Tests: runs the game on from where it is (and puts it back) with a made-up display clock of `hz` pictures per second, the real pacing and the real scene builder,
// and writes where every object of every picture lies on a 1920x1080 screen. Exact, whatever the load of the PC. Lines of the file:
//   P picture,time,scene,phase,ms since the console had the moment    O objectId,flags,texture,corners,x,y,depth    S scene,objects,matched,tracked share
// keys: active low as in InputFrame, one entry per part of the run. Returns a summary. Emulation thread.
QVariantMap motionProbe(EmuSession& e, const QString& file, const QVariantList& keys, int framesPerPart, double hz, const Settings& s, const ProfileRuntime* prof);
}
