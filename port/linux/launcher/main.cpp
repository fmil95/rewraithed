#include "launcher_qt.h"

#include <QtWidgets>

#include <cstdio>
#include <cstring>

#include <unistd.h>

/* The games are 32-bit and use the system's own graphics driver: without its 32-bit
 * libraries, shows the command that installs them. */
static void checkGraphicsDriver()
{
    QProcess ldconfig;
    ldconfig.start("/sbin/ldconfig", {"-p"});
    if (!ldconfig.waitForFinished() || ldconfig.exitCode() != 0)
    {
        return;
    }
    if (ldconfig.readAllStandardOutput().contains("\tlibGL.so.1 (libc6)"))
    {
        return;
    }
    QString message = "The games need the 32-bit graphics driver, which this system does not have.";
    const bool pacman = !QStandardPaths::findExecutable("pacman").isEmpty();
    if (pacman || !QStandardPaths::findExecutable("apt").isEmpty())
    {
        message += "\n\nTo install it, run this in a terminal:\n\n";
        message += pacman ? "sudo pacman -S --needed lib32-mesa lib32-libglvnd"
                          : "sudo dpkg --add-architecture i386 && sudo apt update && sudo apt install libgl1:i386 "
                            "libgl1-mesa-dri:i386";
        message += QString("\n\nWith NVIDIA's own driver, replace %1 with its 32-bit package.")
                       .arg(pacman ? "lib32-mesa" : "libgl1-mesa-dri:i386");
    }
    QMessageBox box(QMessageBox::Warning, "Rewraithed", message);
    box.setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    box.exec();
}

/* "--game rewraithed -area city9 ...": a game without the launcher. The AppImage has no other way
 * in, and the level editor starts a room with it. */
static int playGame(char **arguments)
{
    const QString name = arguments[0] ? arguments[0] : "";
    if (name != "rewraithed" && name != "rewraithed-jly14")
    {
        fprintf(stderr, "--game needs rewraithed or rewraithed-jly14\n");
        return 2;
    }
    const QByteArray program = QFile::encodeName(gameProgram(QFileInfo("/proc/self/exe").symLinkTarget().section('/', 0, -2), name));
    execv(program, arguments);
    perror(program);
    return 1;
}

int main(int argc, char **argv)
{
    if (argc > 1 && !strcmp(argv[1], "--game"))
    {
        return playGame(argv + 2);
    }
    for (int i = 1; i < argc; i++)
    {
        if (!strcmp(argv[i], "--version"))
        {
            printf("Rewraithed %ls\n", REWRAITHED_VERSION);
            return 0;
        }
    }
    QApplication app(argc, argv);
    /* the AppImage has its own bsdtar, which unpacks prototype archives */
    qputenv("PATH", QFile::encodeName(QCoreApplication::applicationDirPath()) + ':' + qgetenv("PATH"));
    checkGraphicsDriver();
    startLauncher(app);
    return 0;
}
