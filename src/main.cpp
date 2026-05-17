#include <QApplication>
#include <QDesktopServices>
#include <QDir>
#include <QDirIterator>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QStringList>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>

#include <fileref.h>
#include <tag.h>
#include <tstring.h>

#include <algorithm>

static QString tagToQString(const TagLib::String &value)
{
    return QString::fromUtf8(value.toCString(true)).trimmed();
}

static QString trackDisplayName(const QString &path, const QString &baseFolder)
{
    TagLib::FileRef file(path.toUtf8().constData());

    QDir baseDir(baseFolder);
    QString fallback = baseDir.relativeFilePath(path);

    if (file.isNull() || !file.tag()) {
        return fallback;
    }

    TagLib::Tag *tag = file.tag();

    QString artist = tagToQString(tag->artist());
    QString album = tagToQString(tag->album());
    QString title = tagToQString(tag->title());
    unsigned int track = tag->track();
    unsigned int year = tag->year();

    if (title.isEmpty()) {
        title = QFileInfo(path).completeBaseName();
    }

    QStringList parts;

    if (!artist.isEmpty()) {
        parts << artist;
    }

    if (year > 0 && !album.isEmpty()) {
        parts << QString("%1 - %2").arg(year).arg(album);
    } else if (!album.isEmpty()) {
        parts << album;
    }

    QString trackTitle;

    if (track > 0) {
        trackTitle = QString("%1. %2").arg(track, 2, 10, QChar('0')).arg(title);
    } else {
        trackTitle = title;
    }

    parts << trackTitle;

    return parts.join(" / ");
}

class MainWindow : public QWidget
{
public:
    MainWindow()
    {
        setWindowTitle("JesterPlayer 0.2");
        resize(950, 650);

        settings = new QSettings("Jesterace", "JesterPlayer", this);

        auto *mainLayout = new QVBoxLayout(this);

        titleLabel = new QLabel("JesterPlayer 0.2 - MP3 Tag Scanner");
        titleLabel->setStyleSheet("font-size: 20px; font-weight: bold;");

        folderLabel = new QLabel("No music folder selected yet.");
        trackList = new QListWidget();

        auto *buttonRow = new QHBoxLayout();

        auto *chooseFolderButton = new QPushButton("Choose Music Folder");
        auto *rescanButton = new QPushButton("Rescan");
        auto *openSelectedButton = new QPushButton("Open Selected");

        buttonRow->addWidget(chooseFolderButton);
        buttonRow->addWidget(rescanButton);
        buttonRow->addWidget(openSelectedButton);
        buttonRow->addStretch();

        statusLabel = new QLabel("Ready.");

        mainLayout->addWidget(titleLabel);
        mainLayout->addWidget(folderLabel);
        mainLayout->addLayout(buttonRow);
        mainLayout->addWidget(trackList);
        mainLayout->addWidget(statusLabel);

        connect(chooseFolderButton, &QPushButton::clicked, this, [this]() {
            chooseMusicFolder();
        });

        connect(rescanButton, &QPushButton::clicked, this, [this]() {
            if (musicFolder.isEmpty()) {
                QMessageBox::information(this, "No folder", "Choose a music folder first.");
                return;
            }

            scanMusicFolder(musicFolder);
        });

        connect(openSelectedButton, &QPushButton::clicked, this, [this]() {
            openSelectedTrack();
        });

        connect(trackList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *) {
            openSelectedTrack();
        });

        musicFolder = settings->value("musicFolder").toString();

        if (!musicFolder.isEmpty() && QDir(musicFolder).exists()) {
            scanMusicFolder(musicFolder);
        }
    }

private:
    QSettings *settings = nullptr;
    QLabel *titleLabel = nullptr;
    QLabel *folderLabel = nullptr;
    QLabel *statusLabel = nullptr;
    QListWidget *trackList = nullptr;
    QString musicFolder;

    void chooseMusicFolder()
    {
        QString folder = QFileDialog::getExistingDirectory(
            this,
            "Choose your music folder",
            musicFolder.isEmpty() ? QDir::homePath() : musicFolder
        );

        if (folder.isEmpty()) {
            return;
        }

        musicFolder = folder;
        settings->setValue("musicFolder", musicFolder);
        scanMusicFolder(musicFolder);
    }

    void scanMusicFolder(const QString &folder)
    {
        trackList->clear();

        folderLabel->setText("Music folder: " + folder);
        statusLabel->setText("Scanning tags...");

        QStringList tracks;

        QDirIterator it(
            folder,
            QStringList() << "*.mp3" << "*.MP3",
            QDir::Files,
            QDirIterator::Subdirectories
        );

        while (it.hasNext()) {
            tracks << it.next();
        }

        std::sort(tracks.begin(), tracks.end(), [](const QString &a, const QString &b) {
            return QString::localeAwareCompare(a, b) < 0;
        });

        for (const QString &path : tracks) {
            QString displayName = trackDisplayName(path, folder);

            auto *item = new QListWidgetItem(displayName);
            item->setToolTip(path);
            item->setData(Qt::UserRole, path);

            trackList->addItem(item);
        }

        statusLabel->setText(QString("Found %1 MP3 file(s).").arg(tracks.size()));
    }

    void openSelectedTrack()
    {
        auto *item = trackList->currentItem();

        if (!item) {
            QMessageBox::information(this, "No track selected", "Select a track first.");
            return;
        }

        QString path = item->data(Qt::UserRole).toString();

        if (!QFileInfo::exists(path)) {
            QMessageBox::warning(this, "Missing file", "That file no longer exists.");
            return;
        }

        QDesktopServices::openUrl(QUrl::fromLocalFile(path));
    }
};

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    MainWindow window;
    window.show();

    return app.exec();
}
