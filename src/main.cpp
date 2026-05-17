#include <QApplication>
#include <QAudioOutput>
#include <QDir>
#include <QDirIterator>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMediaPlayer>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QSlider>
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

static QString formatTime(qint64 ms)
{
    qint64 totalSeconds = ms / 1000;
    qint64 minutes = totalSeconds / 60;
    qint64 seconds = totalSeconds % 60;

    return QString("%1:%2")
        .arg(minutes)
        .arg(seconds, 2, 10, QChar('0'));
}

static QString trackDisplayName(const QString &path, const QString &baseFolder)
{
    QByteArray pathBytes = path.toUtf8();
    TagLib::FileRef file(pathBytes.constData());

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
        setWindowTitle("JesterPlayer 0.6");
        resize(1000, 740);

        settings = new QSettings("Jesterace", "JesterPlayer", this);

        player = new QMediaPlayer(this);
        audioOutput = new QAudioOutput(this);
        player->setAudioOutput(audioOutput);
        audioOutput->setVolume(0.80);

        auto *mainLayout = new QVBoxLayout(this);

        titleLabel = new QLabel("JesterPlayer 0.6 - MP3 Library Player");
        titleLabel->setStyleSheet("font-size: 20px; font-weight: bold;");

        folderLabel = new QLabel("No music folder selected yet.");
        nowPlayingLabel = new QLabel("Now playing: nothing");

        searchEdit = new QLineEdit();
        searchEdit->setPlaceholderText("Search artist, album, title, or filename...");

        trackList = new QListWidget();

        auto *topButtonRow = new QHBoxLayout();

        auto *chooseFolderButton = new QPushButton("Choose Music Folder");
        auto *rescanButton = new QPushButton("Rescan");

        topButtonRow->addWidget(chooseFolderButton);
        topButtonRow->addWidget(rescanButton);
        topButtonRow->addStretch();

        auto *playbackRow = new QHBoxLayout();

        auto *previousButton = new QPushButton("Previous");
        auto *playButton = new QPushButton("Play Selected");
        auto *pauseButton = new QPushButton("Pause / Resume");
        auto *stopButton = new QPushButton("Stop");
        auto *nextButton = new QPushButton("Next");

        volumeSlider = new QSlider(Qt::Horizontal);
        volumeSlider->setRange(0, 100);
        volumeSlider->setValue(80);
        volumeSlider->setMaximumWidth(200);

        playbackRow->addWidget(previousButton);
        playbackRow->addWidget(playButton);
        playbackRow->addWidget(pauseButton);
        playbackRow->addWidget(stopButton);
        playbackRow->addWidget(nextButton);
        playbackRow->addStretch();
        playbackRow->addWidget(new QLabel("Volume"));
        playbackRow->addWidget(volumeSlider);

        auto *seekRow = new QHBoxLayout();

        positionLabel = new QLabel("0:00");
        durationLabel = new QLabel("0:00");

        positionSlider = new QSlider(Qt::Horizontal);
        positionSlider->setRange(0, 0);

        seekRow->addWidget(positionLabel);
        seekRow->addWidget(positionSlider);
        seekRow->addWidget(durationLabel);

        statusLabel = new QLabel("Ready.");

        mainLayout->addWidget(titleLabel);
        mainLayout->addWidget(folderLabel);
        mainLayout->addLayout(topButtonRow);
        mainLayout->addWidget(searchEdit);
        mainLayout->addWidget(trackList);
        mainLayout->addLayout(playbackRow);
        mainLayout->addLayout(seekRow);
        mainLayout->addWidget(nowPlayingLabel);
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

        connect(searchEdit, &QLineEdit::textChanged, this, [this]() {
            applySearchFilter();
        });

        connect(previousButton, &QPushButton::clicked, this, [this]() {
            playRelativeTrack(-1);
        });

        connect(playButton, &QPushButton::clicked, this, [this]() {
            playSelectedTrack();
        });

        connect(pauseButton, &QPushButton::clicked, this, [this]() {
            if (player->playbackState() == QMediaPlayer::PlayingState) {
                player->pause();
            } else {
                player->play();
            }
        });

        connect(stopButton, &QPushButton::clicked, this, [this]() {
            player->stop();
            positionSlider->setValue(0);
            positionLabel->setText("0:00");
            statusLabel->setText("Stopped.");
        });

        connect(nextButton, &QPushButton::clicked, this, [this]() {
            playRelativeTrack(1);
        });

        connect(volumeSlider, &QSlider::valueChanged, this, [this](int value) {
            audioOutput->setVolume(value / 100.0);
        });

        connect(positionSlider, &QSlider::sliderPressed, this, [this]() {
            userSeeking = true;
        });

        connect(positionSlider, &QSlider::sliderMoved, this, [this](int value) {
            positionLabel->setText(formatTime(value));
        });

        connect(positionSlider, &QSlider::sliderReleased, this, [this]() {
            player->setPosition(positionSlider->value());
            userSeeking = false;
        });

        connect(trackList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *) {
            playSelectedTrack();
        });

        connect(player, &QMediaPlayer::durationChanged, this, [this](qint64 duration) {
            durationMs = duration;

            int sliderMax = static_cast<int>(duration);
            positionSlider->setRange(0, sliderMax);

            durationLabel->setText(formatTime(duration));
        });

        connect(player, &QMediaPlayer::positionChanged, this, [this](qint64 position) {
            if (!userSeeking) {
                positionSlider->setValue(static_cast<int>(position));
                positionLabel->setText(formatTime(position));
            }
        });

        connect(player, &QMediaPlayer::playbackStateChanged, this, [this](QMediaPlayer::PlaybackState state) {
            if (state == QMediaPlayer::PlayingState) {
                statusLabel->setText("Playing.");
            } else if (state == QMediaPlayer::PausedState) {
                statusLabel->setText("Paused.");
            } else {
                statusLabel->setText("Stopped.");
            }
        });

        connect(player, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus status) {
            if (status == QMediaPlayer::EndOfMedia) {
                playRelativeTrack(1);
            }
        });

        connect(player, &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error, const QString &errorString) {
            if (!errorString.isEmpty()) {
                QMessageBox::warning(this, "Playback error", errorString);
            }
        });

        musicFolder = settings->value("musicFolder").toString();

        if (!musicFolder.isEmpty() && QDir(musicFolder).exists()) {
            folderLabel->setText("Remembered music folder: " + musicFolder);
            statusLabel->setText("Ready. Click Rescan to load your saved music folder.");
        }
    }

private:
    QSettings *settings = nullptr;
    QLabel *titleLabel = nullptr;
    QLabel *folderLabel = nullptr;
    QLabel *statusLabel = nullptr;
    QLabel *nowPlayingLabel = nullptr;
    QLabel *positionLabel = nullptr;
    QLabel *durationLabel = nullptr;
    QLineEdit *searchEdit = nullptr;
    QListWidget *trackList = nullptr;
    QSlider *volumeSlider = nullptr;
    QSlider *positionSlider = nullptr;
    QMediaPlayer *player = nullptr;
    QAudioOutput *audioOutput = nullptr;
    QString musicFolder;
    qint64 durationMs = 0;
    bool userSeeking = false;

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

        applySearchFilter();
    }

    void applySearchFilter()
    {
        QString searchText;

        if (searchEdit) {
            searchText = searchEdit->text().trimmed();
        }

        int total = trackList->count();
        int shown = 0;

        for (int i = 0; i < total; ++i) {
            auto *item = trackList->item(i);

            if (!item) {
                continue;
            }

            bool matches = searchText.isEmpty()
                || item->text().contains(searchText, Qt::CaseInsensitive)
                || item->toolTip().contains(searchText, Qt::CaseInsensitive);

            item->setHidden(!matches);

            if (matches) {
                shown++;
            }
        }

        if (searchText.isEmpty()) {
            statusLabel->setText(QString("Found %1 MP3 file(s).").arg(total));
        } else {
            statusLabel->setText(QString("Showing %1 of %2 track(s).").arg(shown).arg(total));
        }
    }

    void playSelectedTrack()
    {
        int row = trackList->currentRow();

        if (row < 0) {
            QMessageBox::information(this, "No track selected", "Select a track first.");
            return;
        }

        playTrackAtRow(row);
    }

    void playRelativeTrack(int offset)
    {
        int count = trackList->count();

        if (count == 0) {
            QMessageBox::information(this, "No tracks", "Choose a music folder first.");
            return;
        }

        int visibleCount = 0;

        for (int i = 0; i < count; ++i) {
            auto *item = trackList->item(i);

            if (item && !item->isHidden()) {
                visibleCount++;
            }
        }

        if (visibleCount == 0) {
            QMessageBox::information(this, "No visible tracks", "Clear the search or choose a different search term.");
            return;
        }

        int row = trackList->currentRow();

        if (row < 0 || !trackList->item(row) || trackList->item(row)->isHidden()) {
            row = offset >= 0 ? -1 : 0;
        }

        for (int i = 0; i < count; ++i) {
            row = (row + offset + count) % count;

            auto *item = trackList->item(row);

            if (item && !item->isHidden()) {
                playTrackAtRow(row);
                return;
            }
        }
    }

    void playTrackAtRow(int row)
    {
        if (row < 0 || row >= trackList->count()) {
            return;
        }

        auto *item = trackList->item(row);

        if (!item) {
            return;
        }

        QString path = item->data(Qt::UserRole).toString();

        if (!QFileInfo::exists(path)) {
            QMessageBox::warning(this, "Missing file", "That file no longer exists.");
            return;
        }

        trackList->setCurrentRow(row);

        positionSlider->setValue(0);
        positionLabel->setText("0:00");
        durationLabel->setText("0:00");
        durationMs = 0;

        player->setSource(QUrl::fromLocalFile(path));
        player->play();

        nowPlayingLabel->setText("Now playing: " + item->text());
        statusLabel->setText("Playing.");
    }
};

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    MainWindow window;
    window.show();

    return app.exec();
}
