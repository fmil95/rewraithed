#ifndef REWRAITHED_LAUNCHER_QT_H
#define REWRAITHED_LAUNCHER_QT_H

#include <windows.h>

class QApplication;
class QString;

extern "C" int wWinMain(HINSTANCE instance, HINSTANCE previous, PWSTR commandLine, int show); /* launcher.c */

/* Runs the Windows launcher's wWinMain on Qt until its window closes. */
void startLauncher(QApplication &app);

/* A game's program: beside the launcher, whose folder this is, or in the AppImage in usr/games. */
QString gameProgram(const QString &folder, const QString &name);

#endif
