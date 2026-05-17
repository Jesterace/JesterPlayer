#include <QApplication>
#include <QAction>
#include <QAudioOutput>
#include <QCheckBox>
#include <QDir>
#include <QDirIterator>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMediaPlayer>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QRandomGenerator>
#include <QSettings>
#include <QSlider>
#include <QStringList>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QUrl>
#include <QVBoxLayout>
#include <QVector>
#include <QWidget>

#include <fileref.h>
#include <tag.h>
#include <tstring.h>

#include <algorithm>

enum CustomRoles {
    PathRole = Qt::UserRole,
    SearchRole,
    IsTrackRole
};

struct TrackInfo {
    QString path;
    QString relativePath;
    QString artist;
    QString album;
    QString title;
    unsigned int track = 0;
    unsigned int year = 0;
    QString searchText;
};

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

static QString albumDisplayName(const TrackInfo &track)
{
    if (track.year > 0 && track.album != "Unknown Album") {
        return QString("%1 - %2").arg(track.year).arg(track.album);
    }

    return track.album;
}

static QString trackDisplayName(const TrackInfo &track)
{
    if (track.track > 0) {
        return QString("%1. %2")
            .arg(track.track, 2, 10, QChar('0'))
            .arg(track.title);
    }

    return track.title;
}

static TrackInfo readTrackInfo(const QString &path, const QString &baseFolder)
{
    TrackInfo info;
    info.path = path;

    QDir baseDir(baseFolder);
    info.relativePath = baseDir.relativeFilePath(path);

    QFileInfo fileInfo(path);

    info.artist = "Unknown Artist";
    info.album = "Unknown Album";
    info.title = fileInfo.completeBaseName();

    QByteArray pathBytes = path.toUtf8();
    TagLib::FileRef file(pathBytes.constData());

    if (!file.isNull() && file.tag()) {
        TagLib::Tag *tag = file.tag();

        QString artist = tagToQString(tag->artist());
        QString album = tagToQString(tag->album());
        QString title = tagToQString(tag->title());

        if (!artist.isEmpty()) {
            info.artist = artist;
        }

        if (!album.isEmpty()) {
            info.album = album;
        }

        if (!title.isEmpty()) {
            info.title = title;
        }

        info.track = tag->track();
        info.year = tag->year();
    }

    info.searchText = QString("%1\n%2\n%3\n%4\n%5")
        .arg(info.artist)
        .arg(info.album)
        .arg(info.title)
        .arg(info.relativePath)
        .arg(info.path);

    return info;
}

static bool trackLessThan(const TrackInfo &a, const TrackInfo &b)
{
    int artistCompare = QString::localeAwareCompare(a.artist.toCaseFolded(), b.artist.toCaseFolded());
    if (artistCompare != 0) {
        return artistCompare < 0;
    }

    if (a.year != b.year) {
        return a.year < b.year;
    }

    int albumCompare = QString::localeAwareCompare(a.album.toCaseFolded(), b.album.toCaseFolded());
    if (albumCompare != 0) {
        return albumCompare < 0;
    }

    if (a.track != b.track) {
        return a.track < b.track;
    }

    int titleCompare = QString::localeAwareCompare(a.title.toCaseFolded(), b.title.toCaseFolded());
    if (titleCompare != 0) {
        return titleCompare < 0;
    }

    return QString::localeAwareCompare(a.relativePath.toCaseFolded(), b.relativePath.toCaseFolded()) < 0;
}

class MainWindow : public QWidget
{
public:
    MainWindow()
    {
        setWindowTitle("JesterPlayer 0.8.2");
        resize(1050, 760);

        settings = new QSettings("Jesterace", "JesterPlayer", this);

        player = new QMediaPlayer(this);
        audioOutput = new QAudioOutput(this);
        player->setAudioOutput(audioOutput);

        int savedVolume = settings->value("volume", 80).toInt();

        if (savedVolume < 0) {
            savedVolume = 0;
        }

        if (savedVolume > 100) {
            savedVolume = 100;
        }

        audioOutput->setVolume(savedVolume / 100.0);

        auto *mainLayout = new QVBoxLayout(this);

        auto *menuBar = new QMenuBar(this);
        mainLayout->setMenuBar(menuBar);

        auto *fileMenu = menuBar->addMenu("File");
        auto *chooseFolderAction = fileMenu->addAction("Choose Music Folder");
        auto *rescanAction = fileMenu->addAction("Rescan Library");
        fileMenu->addSeparator();
        auto *quitAction = fileMenu->addAction("Quit");

        auto *playbackMenu = menuBar->addMenu("Playback");
        auto *previousAction = playbackMenu->addAction("Previous");
        auto *playSelectedAction = playbackMenu->addAction("Play Selected");
        auto *pauseResumeAction = playbackMenu->addAction("Pause / Resume");
        auto *stopAction = playbackMenu->addAction("Stop");
        auto *nextAction = playbackMenu->addAction("Next");
        playbackMenu->addSeparator();
        auto *shuffleAction = playbackMenu->addAction("Shuffle");
        auto *repeatOneAction = playbackMenu->addAction("Repeat One");
        shuffleAction->setCheckable(true);
        repeatOneAction->setCheckable(true);

        auto *helpMenu = menuBar->addMenu("Help");
        auto *aboutAction = helpMenu->addAction("About JesterPlayer");

        titleLabel = new QLabel("JesterPlayer 0.8.2 - MP3 Library Player");
        titleLabel->setStyleSheet("font-size: 20px; font-weight: bold;");

        folderLabel = new QLabel("No music folder selected yet.");
        nowPlayingLabel = new QLabel("Now playing: nothing");

        searchEdit = new QLineEdit();
        searchEdit->setPlaceholderText("Search artist, album, title, or filename...");

        libraryTree = new QTreeWidget();
        libraryTree->setHeaderHidden(true);
        libraryTree->setAlternatingRowColors(true);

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

        shuffleCheck = new QCheckBox("Shuffle");
        repeatOneCheck = new QCheckBox("Repeat One");

        shuffleCheck->setChecked(settings->value("shuffle", false).toBool());
        repeatOneCheck->setChecked(settings->value("repeatOne", false).toBool());

        shuffleAction->setChecked(shuffleCheck->isChecked());
        repeatOneAction->setChecked(repeatOneCheck->isChecked());

        volumeSlider = new QSlider(Qt::Horizontal);
        volumeSlider->setRange(0, 100);
        volumeSlider->setValue(savedVolume);
        volumeSlider->setMaximumWidth(200);

        playbackRow->addWidget(previousButton);
        playbackRow->addWidget(playButton);
        playbackRow->addWidget(pauseButton);
        playbackRow->addWidget(stopButton);
        playbackRow->addWidget(nextButton);
        playbackRow->addWidget(shuffleCheck);
        playbackRow->addWidget(repeatOneCheck);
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
        mainLayout->addWidget(libraryTree);
        mainLayout->addLayout(playbackRow);
        mainLayout->addLayout(seekRow);
        mainLayout->addWidget(nowPlayingLabel);
        mainLayout->addWidget(statusLabel);

        connect(chooseFolderAction, &QAction::triggered, this, [this](bool) {
            chooseMusicFolder();
        });

        connect(rescanAction, &QAction::triggered, this, [this](bool) {
            if (musicFolder.isEmpty()) {
                QMessageBox::information(this, "No folder", "Choose a music folder first.");
                return;
            }

            scanMusicFolder(musicFolder);
        });

        connect(quitAction, &QAction::triggered, this, [](bool) {
            QApplication::quit();
        });

        connect(previousAction, &QAction::triggered, this, [this](bool) {
            playRelativeTrack(-1);
        });

        connect(playSelectedAction, &QAction::triggered, this, [this](bool) {
            playSelectedTrack();
        });

        connect(pauseResumeAction, &QAction::triggered, this, [this](bool) {
            if (player->playbackState() == QMediaPlayer::PlayingState) {
                player->pause();
            } else {
                player->play();
            }
        });

        connect(stopAction, &QAction::triggered, this, [this](bool) {
            player->stop();
            positionSlider->setValue(0);
            positionLabel->setText("0:00");
            statusLabel->setText("Stopped.");
        });

        connect(nextAction, &QAction::triggered, this, [this](bool) {
            playNextTrack();
        });

        connect(shuffleAction, &QAction::toggled, this, [this](bool checked) {
            if (shuffleCheck) {
                shuffleCheck->setChecked(checked);
            }
        });

        connect(repeatOneAction, &QAction::toggled, this, [this](bool checked) {
            if (repeatOneCheck) {
                repeatOneCheck->setChecked(checked);
            }
        });

        connect(aboutAction, &QAction::triggered, this, [this](bool) {
            QMessageBox::about(
                this,
                "About JesterPlayer",
                "JesterPlayer 0.8.2\n\n"
                "A simple local MP3 library player built by Jesterace.\n\n"
                "Features:\n"
                "- Artist → Album → Tracks library view\n"
                "- Search filter\n"
                "- MP3 tag reading with TagLib\n"
                "- Qt Multimedia playback\n"
                "- Shuffle, Repeat One, seek, and volume memory"
            );
        });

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
            playNextTrack();
        });

        connect(volumeSlider, &QSlider::valueChanged, this, [this](int value) {
            audioOutput->setVolume(value / 100.0);
            settings->setValue("volume", value);
        });

        connect(shuffleCheck, &QCheckBox::toggled, this, [this, shuffleAction](bool checked) {
            settings->setValue("shuffle", checked);
            shuffleAction->setChecked(checked);
        });

        connect(repeatOneCheck, &QCheckBox::toggled, this, [this, repeatOneAction](bool checked) {
            settings->setValue("repeatOne", checked);
            repeatOneAction->setChecked(checked);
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

        connect(libraryTree, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *, int) {
            playSelectedTrack();
        });

        connect(player, &QMediaPlayer::durationChanged, this, [this](qint64 duration) {
            durationMs = duration;
            positionSlider->setRange(0, static_cast<int>(duration));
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
                if (repeatOneCheck && repeatOneCheck->isChecked()) {
                    replayCurrentTrack();
                } else {
                    playNextTrack();
                }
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
    QTreeWidget *libraryTree = nullptr;
    QCheckBox *shuffleCheck = nullptr;
    QCheckBox *repeatOneCheck = nullptr;
    QSlider *volumeSlider = nullptr;
    QSlider *positionSlider = nullptr;
    QMediaPlayer *player = nullptr;
    QAudioOutput *audioOutput = nullptr;
    QVector<QTreeWidgetItem *> trackItems;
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
        libraryTree->clear();
        trackItems.clear();

        folderLabel->setText("Music folder: " + folder);
        statusLabel->setText("Scanning tags...");

        QVector<TrackInfo> tracks;

        QDirIterator it(
            folder,
            QStringList() << "*.mp3" << "*.MP3",
            QDir::Files,
            QDirIterator::Subdirectories
        );

        while (it.hasNext()) {
            tracks.push_back(readTrackInfo(it.next(), folder));
        }

        std::sort(tracks.begin(), tracks.end(), trackLessThan);

        QString currentArtistKey;
        QString currentAlbumKey;

        QTreeWidgetItem *artistItem = nullptr;
        QTreeWidgetItem *albumItem = nullptr;

        for (const TrackInfo &track : tracks) {
            QString artistKey = track.artist.toCaseFolded();
            QString albumKey = QString("%1\t%2").arg(track.year).arg(track.album.toCaseFolded());

            if (artistKey != currentArtistKey) {
                artistItem = new QTreeWidgetItem(libraryTree);
                artistItem->setText(0, track.artist);
                artistItem->setData(0, IsTrackRole, false);

                currentArtistKey = artistKey;
                currentAlbumKey.clear();
                albumItem = nullptr;
            }

            if (albumKey != currentAlbumKey) {
                albumItem = new QTreeWidgetItem(artistItem);
                albumItem->setText(0, albumDisplayName(track));
                albumItem->setData(0, IsTrackRole, false);

                currentAlbumKey = albumKey;
            }

            auto *trackItem = new QTreeWidgetItem(albumItem);
            trackItem->setText(0, trackDisplayName(track));
            trackItem->setToolTip(0, track.path);
            trackItem->setData(0, PathRole, track.path);
            trackItem->setData(0, SearchRole, track.searchText);
            trackItem->setData(0, IsTrackRole, true);

            trackItems.push_back(trackItem);
        }

        libraryTree->collapseAll();
        applySearchFilter();
    }

    bool isTrackItem(QTreeWidgetItem *item) const
    {
        return item && item->data(0, IsTrackRole).toBool();
    }

    QTreeWidgetItem *firstVisibleTrackUnder(QTreeWidgetItem *root) const
    {
        if (!root || root->isHidden()) {
            return nullptr;
        }

        if (isTrackItem(root)) {
            return root;
        }

        for (int i = 0; i < root->childCount(); ++i) {
            QTreeWidgetItem *found = firstVisibleTrackUnder(root->child(i));

            if (found) {
                return found;
            }
        }

        return nullptr;
    }

    QTreeWidgetItem *firstVisibleTrack() const
    {
        for (QTreeWidgetItem *item : trackItems) {
            if (item && !item->isHidden()) {
                return item;
            }
        }

        return nullptr;
    }

    QTreeWidgetItem *selectedPlayableTrack() const
    {
        QTreeWidgetItem *item = libraryTree->currentItem();

        if (!item) {
            return firstVisibleTrack();
        }

        if (isTrackItem(item) && !item->isHidden()) {
            return item;
        }

        QTreeWidgetItem *childTrack = firstVisibleTrackUnder(item);

        if (childTrack) {
            return childTrack;
        }

        return firstVisibleTrack();
    }

    void applySearchFilter()
    {
        QString searchText;

        if (searchEdit) {
            searchText = searchEdit->text().trimmed();
        }

        int shownTracks = 0;

        for (int artistIndex = 0; artistIndex < libraryTree->topLevelItemCount(); ++artistIndex) {
            QTreeWidgetItem *artistItem = libraryTree->topLevelItem(artistIndex);
            bool artistHasVisibleTracks = false;

            for (int albumIndex = 0; albumIndex < artistItem->childCount(); ++albumIndex) {
                QTreeWidgetItem *albumItem = artistItem->child(albumIndex);
                bool albumHasVisibleTracks = false;

                for (int trackIndex = 0; trackIndex < albumItem->childCount(); ++trackIndex) {
                    QTreeWidgetItem *trackItem = albumItem->child(trackIndex);

                    QString haystack = trackItem->data(0, SearchRole).toString();

                    bool matches = searchText.isEmpty()
                        || haystack.contains(searchText, Qt::CaseInsensitive)
                        || trackItem->text(0).contains(searchText, Qt::CaseInsensitive);

                    trackItem->setHidden(!matches);

                    if (matches) {
                        shownTracks++;
                        albumHasVisibleTracks = true;
                        artistHasVisibleTracks = true;
                    }
                }

                albumItem->setHidden(!albumHasVisibleTracks);
            }

            artistItem->setHidden(!artistHasVisibleTracks);
        }

        if (searchText.isEmpty()) {
            libraryTree->collapseAll();
            statusLabel->setText(QString("Found %1 MP3 file(s).").arg(trackItems.size()));
        } else {
            libraryTree->expandAll();
            statusLabel->setText(QString("Showing %1 of %2 track(s).").arg(shownTracks).arg(trackItems.size()));
        }
    }

    void playSelectedTrack()
    {
        QTreeWidgetItem *item = selectedPlayableTrack();

        if (!item) {
            QMessageBox::information(this, "No track selected", "Select a track first.");
            return;
        }

        playTrackItem(item);
    }

    QVector<QTreeWidgetItem *> visibleTrackItems() const
    {
        QVector<QTreeWidgetItem *> visible;

        for (QTreeWidgetItem *item : trackItems) {
            if (item && !item->isHidden()) {
                visible.push_back(item);
            }
        }

        return visible;
    }

    void replayCurrentTrack()
    {
        QTreeWidgetItem *current = libraryTree->currentItem();

        if (!isTrackItem(current) || current->isHidden()) {
            current = selectedPlayableTrack();
        }

        if (current) {
            playTrackItem(current);
        }
    }

    void playRandomVisibleTrack()
    {
        QVector<QTreeWidgetItem *> visible = visibleTrackItems();

        if (visible.isEmpty()) {
            QMessageBox::information(this, "No visible tracks", "Clear the search or choose a different search term.");
            return;
        }

        int index = QRandomGenerator::global()->bounded(visible.size());

        QTreeWidgetItem *current = libraryTree->currentItem();

        if (visible.size() > 1 && visible.at(index) == current) {
            index = (index + 1) % visible.size();
        }

        playTrackItem(visible.at(index));
    }

    void playNextTrack()
    {
        if (shuffleCheck && shuffleCheck->isChecked()) {
            playRandomVisibleTrack();
        } else {
            playRelativeTrack(1);
        }
    }

    void playRelativeTrack(int offset)
    {
        if (trackItems.isEmpty()) {
            QMessageBox::information(this, "No tracks", "Choose a music folder first.");
            return;
        }

        int visibleCount = 0;

        for (QTreeWidgetItem *item : trackItems) {
            if (item && !item->isHidden()) {
                visibleCount++;
            }
        }

        if (visibleCount == 0) {
            QMessageBox::information(this, "No visible tracks", "Clear the search or choose a different search term.");
            return;
        }

        QTreeWidgetItem *current = libraryTree->currentItem();

        if (!isTrackItem(current) || current->isHidden()) {
            current = selectedPlayableTrack();
        }

        int index = trackItems.indexOf(current);

        if (index < 0) {
            index = offset >= 0 ? -1 : trackItems.size();
        }

        for (int i = 0; i < trackItems.size(); ++i) {
            index = (index + offset + trackItems.size()) % trackItems.size();

            QTreeWidgetItem *candidate = trackItems.at(index);

            if (candidate && !candidate->isHidden()) {
                playTrackItem(candidate);
                return;
            }
        }
    }

    void playTrackItem(QTreeWidgetItem *item)
    {
        if (!item || !isTrackItem(item)) {
            return;
        }

        QString path = item->data(0, PathRole).toString();

        if (!QFileInfo::exists(path)) {
            QMessageBox::warning(this, "Missing file", "That file no longer exists.");
            return;
        }

        libraryTree->setCurrentItem(item);
        libraryTree->scrollToItem(item);

        positionSlider->setValue(0);
        positionLabel->setText("0:00");
        durationLabel->setText("0:00");
        durationMs = 0;

        player->setSource(QUrl::fromLocalFile(path));
        player->play();

        QString artist = item->parent() && item->parent()->parent()
            ? item->parent()->parent()->text(0)
            : "";

        QString album = item->parent()
            ? item->parent()->text(0)
            : "";

        QString display = item->text(0);

        if (!artist.isEmpty() && !album.isEmpty()) {
            display = artist + " / " + album + " / " + display;
        }

        nowPlayingLabel->setText("Now playing: " + display);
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
