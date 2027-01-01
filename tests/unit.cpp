#include "emoji.h"
#include "history.h"
#include "keyboard.h"
#include "kwin.h"
#include "pictures.h"
#include "remaps.h"
#include "workspaces.h"

#include <QTemporaryDir>
#include <QTest>

class Unit : public QObject
{
    Q_OBJECT

    static QString copy(History &history, const QString &text)
    {
        QMimeData mime;
        mime.setText(text);
        return history.record(&mime);
    }
    static QString copy(History &history, const QImage &image)
    {
        QMimeData mime;
        mime.setImageData(image);
        return history.record(&mime);
    }
    static QImage picture(QColor color)
    {
        QImage image(40, 20, QImage::Format_RGB32);
        image.fill(color);
        return image;
    }

private Q_SLOTS:
    void copyingAgainMovesItUp()
    {
        QTemporaryDir folder;
        History history(folder.path());
        const auto one = copy(history, "one");
        copy(history, "two");
        QCOMPARE(copy(history, "one"), one);
        QCOMPARE(history.clips().size(), 2);
        QCOMPARE(history.clips()[0].text, "one");
    }

    void secretsAndOurOwnPastesAreNotRecorded()
    {
        QTemporaryDir folder;
        History history(folder.path());
        QMimeData secret;
        secret.setText("hunter2");
        secret.setData("x-kde-passwordManagerHint", "secret");
        QVERIFY(history.record(&secret).isEmpty());
        QMimeData ours;
        ours.setText("x");
        ours.setData(History::OwnMark, "1");
        QVERIFY(history.record(&ours).isEmpty());
        QVERIFY(copy(history, "  \n ").isEmpty());
        QVERIFY(history.clips().isEmpty());
    }

    void pinnedOutliveTheLimitAndClear()
    {
        QTemporaryDir folder;
        History history(folder.path());
        history.setLimit(2);
        history.togglePin(copy(history, "keep me"));
        for (const auto *text : {"a", "b", "c"})
            copy(history, QString(text));
        QCOMPARE(history.clips().size(), 3);
        history.clearUnpinned();
        QCOMPARE(history.clips().size(), 1);
        QCOMPARE(history.clips()[0].text, "keep me");
    }

    void restartKeepsTextPicturesAndFiles()
    {
        QTemporaryDir folder;
        {
            History history(folder.path());
            copy(history, "héllo 👋");
            copy(history, picture(Qt::red));
            QMimeData files;
            files.setUrls({QUrl::fromLocalFile("/tmp/scan.PDF"), QUrl::fromLocalFile("/tmp/notes.odt")});
            history.record(&files);
        }
        History history(folder.path());
        QCOMPARE(history.clips().size(), 3);
        QCOMPARE(history.clips()[0].readableFiles(), QStringList{"/tmp/scan.PDF"});
        QCOMPARE(history.image(history.clips()[1]).pixelColor(3, 3), QColor(Qt::red));
        QCOMPARE(history.clips()[2].text, "héllo 👋");
        const auto open = QFile::permissions(folder.filePath("history.json"))
            & (QFile::ReadGroup | QFile::ReadOther | QFile::WriteGroup | QFile::WriteOther);
        QVERIFY(!open);
    }

    void forgettingOnRestartKeepsOnlyPinned()
    {
        QTemporaryDir folder;
        {
            History history(folder.path());
            history.setKeepAfterRestart(false);
            copy(history, picture(Qt::blue));
            history.togglePin(copy(history, picture(Qt::green)));
            copy(history, "gone");
        }
        History history(folder.path());
        QCOMPARE(history.clips().size(), 1);
        QCOMPARE(QDir(folder.path()).entryList({"*.png"}).size(), 1);
    }

    void deletingAPictureDeletesItsFile()
    {
        QTemporaryDir folder;
        History history(folder.path());
        history.remove(copy(history, picture(Qt::red)));
        QVERIFY(QDir(folder.path()).entryList({"*.png"}).isEmpty());
    }

    void plainTextPasteDropsFormatting()
    {
        QTemporaryDir folder;
        History history(folder.path());
        QMimeData mime;
        mime.setText("bold");
        mime.setHtml("<b>bold</b>");
        const auto *clip = history.find(history.record(&mime));
        QScopedPointer<QMimeData> full(history.mimeFor(*clip)), plain(history.mimeFor(*clip, true));
        QVERIFY(full->hasHtml());
        QVERIFY(!plain->hasHtml());
        QCOMPARE(plain->text(), "bold");
    }

    void emojiSearch_data()
    {
        QTest::addColumn<QString>("query");
        QTest::addColumn<QString>("first");
        QTest::newRow("name") << "thumbs up" << "👍";
        QTest::newRow("half typed") << "thumbs u" << "👍";
        QTest::newRow("animal") << "horse" << "🐎";
        QTest::newRow("food") << "pizza" << "🍕";
        QTest::newRow("fire") << "fire" << "🔥";
        QTest::newRow("short names first") << "hand" << "👋";
        QTest::newRow("capitals") << "Rocket" << "🚀";
    }
    void emojiSearch()
    {
        QFETCH(QString, query);
        QFETCH(QString, first);
        const auto found = searchEmoji(query);
        QVERIFY(!found.isEmpty());
        QCOMPARE(found[0]->symbol, first);
    }
    void emojiSearchFindsNothing()
    {
        QVERIFY(searchEmoji("zzzzqq").isEmpty());
        QVERIFY(searchEmoji("  ").isEmpty());
        QCOMPARE(allEmoji().size(), 1923);
    }

    void accents()
    {
        const auto first = [](const QString &query) { return searchAccents(query).value(0) ? searchAccents(query)[0]->symbol : ""; };
        QCOMPARE(first("e"), "é");
        QCOMPARE(first("E"), "É");
        QCOMPARE(first("n"), "ñ");
        QCOMPARE(first("S"), "ẞ");
        QCOMPARE(first("euro"), "€");
        QCOMPARE(first("degree"), "°");
        QCOMPARE(first("em dash"), "—");
        QCOMPARE(first("half"), "½");
        QCOMPARE(first("v"), "");
        QSet<QString> once;
        for (const auto &accent : allAccents())
            once << accent.symbol;
        QCOMPARE(once.size(), allAccents().size());
    }

    void widths()
    {
        const auto thirds = KWin::parseWidths("1 1 1");
        QCOMPARE(thirds.size(), 3);
        QCOMPARE(thirds[0], 1 / 3.0);
        QCOMPARE(KWin::parseWidths("30, 40, 30%"), (QList<double>{0.3, 0.4, 0.3}));
        for (const auto *bad : {"", "100", "0 1", "1 99", "abc", "1 1 1 1 1 1 1 1 1"})
            QVERIFY2(KWin::parseWidths(bad).isEmpty(), bad);
    }

    void colors()
    {
        QCOMPARE(colorTexts(QColor("#1e90ff")), (QStringList{"#1e90ff", "rgb(30, 144, 255)", "hsl(210, 100%, 56%)"}));
        QCOMPARE(colorTexts(Qt::white)[2], "hsl(0, 0%, 100%)");
    }

    void resizingMakesCopies()
    {
        QTemporaryDir folder;
        const auto file = folder.filePath("a photo.v2.jpg");
        QImage(400, 100, QImage::Format_RGB32).save(file);
        const auto before = QFileInfo(file).size();
        const auto made = resizeCopy(file, 200);
        QCOMPARE(QFileInfo(made).fileName(), "a photo.v2-200.jpg");
        QCOMPARE(QImage(made).size(), QSize(200, 50));
        QCOMPARE(QFileInfo(resizeCopy(file, 200)).fileName(), "a photo.v2-200-2.jpg"); // never over another file
        QCOMPARE(QImage(resizeCopy(file, 4000)).size(), QSize(400, 100)); // never bigger
        QCOMPARE(QFileInfo(file).size(), before);
    }

    void resizingKeepsTheKindOfPicture()
    {
        QTemporaryDir folder;
        QImage clear(300, 300, QImage::Format_ARGB32);
        clear.fill(Qt::transparent);
        clear.save(folder.filePath("logo.png"));
        const auto made = resizeCopy(folder.filePath("logo.png"), 100);
        QCOMPARE(QFileInfo(made).fileName(), "logo-100.png");
        QCOMPARE(QImage(made).pixelColor(5, 5).alpha(), 0);
    }

    void resizingSaysWhyItCannot()
    {
        QTemporaryDir folder;
        QFile file(folder.filePath("broken.png"));
        QVERIFY(file.open(QIODevice::WriteOnly) && file.write("no") == 2);
        file.close();
        QString why;
        QVERIFY(resizeCopy(file.fileName(), 100, &why).isEmpty());
        QVERIFY(!why.isEmpty());
        QCOMPARE(QDir(folder.path()).entryList(QDir::Files).size(), 1);
    }

    void workspacesAreKept()
    {
        QTemporaryDir folder;
        {
            Workspaces all(folder.path(), nullptr);
            QCOMPARE(all.freeName(), "Workspace 1");
            all.captured("Work", R"([{"app":"","class":"b"},{"app":"","class":"a"},{"app":"","class":"b"}])");
            all.captured("Workspace 1", R"([{"app":"","class":"c"}])");
            all.captured("Empty", "[]");
            QCOMPARE(all.freeName(), "Workspace 2");
            all.captured("Workspace 1", R"([{"app":"","class":"d"}])");
        }
        Workspaces all(folder.path(), nullptr);
        QCOMPARE(all.names(), (QStringList{"Work", "Workspace 1"}));
        QCOMPARE(all.apps("Work"), "a, b ×2");
        QCOMPARE(all.apps("Workspace 1"), "d");
        all.remove("Work");
        QCOMPARE(all.names(), QStringList{"Workspace 1"});
    }

    void launchers()
    {
        QTemporaryDir folder;
        qputenv("XDG_DATA_HOME", folder.path().toUtf8());
        QDir(folder.path()).mkpath("applications");
        const auto write = [&](const QString &name, const QByteArray &text) {
            QFile file(folder.filePath("applications/" + name));
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write(text);
        };
        write("org.test.one.desktop", "[Desktop Entry]\nName=One\nName[es]=Uno\n[Desktop Action x]\nName=Wrong\n");
        write("two-launcher.desktop", "[Desktop Entry]\nName=Two\nStartupWMClass=TwoWindow\n");
        QCOMPARE(findLauncher("org.test.one", "one").name, "One");
        QCOMPARE(findLauncher("", "twowindow").id, "two-launcher");
        QVERIFY(findLauncher("", "nothing-has-this-name").id.isEmpty());
        qunsetenv("XDG_DATA_HOME");
    }

    void remappedKeys()
    {
        QTemporaryDir folder;
        qputenv("XDG_CONFIG_HOME", folder.path().toUtf8());
        const auto read = [&](const QString &name) {
            QFile file(folder.filePath(name));
            return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
        };
        const auto caps = Remaps::keyAt(66), a = Remaps::keyAt(38);
        QCOMPARE(caps.from, "CAPS");
        QCOMPARE(caps.label, "Caps Lock");
        QCOMPARE(a.label, "A");
        {
            Remaps remaps(folder.path());
            QCOMPARE(remaps.setKey({caps.from, caps.label, "Escape"}), "");
            QCOMPARE(remaps.setKey({a.from, a.label, "b"}), "");
            QCOMPARE(remaps.setKey({"ESC", "Esc", "Control_L"}), "");
            // One that cannot work changes nothing.
            const auto before = read("xkb/symbols/mousecompanion");
            QVERIFY(!remaps.setKey({"NOPE", "?", "Escape"}).isEmpty());
            QCOMPARE(read("xkb/symbols/mousecompanion"), before);
            QCOMPARE(remaps.keys().size(), 3);
            QVERIFY(read("kxkbrc").contains("mousecompanion:keys"));
        }
        Remaps remaps(folder.path());
        QCOMPARE(remaps.keys().size(), 3);
        for (const auto &key : QList(remaps.keys()))
            QCOMPARE(remaps.removeKey(key.from), "");
        QVERIFY(!QFile::exists(folder.filePath("xkb/rules/evdev")));
        QVERIFY(!read("kxkbrc").contains("mousecompanion"));
        qunsetenv("XDG_CONFIG_HOME");
    }

    void everyKeyIsReal()
    {
        for (const auto &key : knownKeys()) {
            if (key.qt != Qt::Key_unknown)
                QVERIFY2(symbolFor(QKeySequence(key.qt)) != 0, qPrintable(key.label));
        }
        QCOMPARE(symbolFor(QKeySequence("Ctrl+C")), uint('c'));
        QCOMPARE(symbolFor(QKeySequence("Alt+Left")), 0xff51u);
    }

    void terminals()
    {
        QVERIFY(Keyboard::isTerminal("org.kde.konsole"));
        QVERIFY(Keyboard::isTerminal("Alacritty"));
        QVERIFY(!Keyboard::isTerminal("firefox"));
        QVERIFY(!Keyboard::isTerminal(""));
    }
};

QTEST_MAIN(Unit)
#include "unit.moc"
