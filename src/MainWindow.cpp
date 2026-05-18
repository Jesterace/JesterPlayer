#include "MainWindow.h"

#include "TrackInfo.h"

#include <QAction>
#include <QApplication>
#include <QAudioOutput>
#include <QCheckBox>
#include <QDir>
#include <QDirIterator>
#include <QEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMenuBar>
#include <QMediaPlayer>
#include <QMessageBox>
#include <QPixmap>
#include <QPushButton>
#include <QRandomGenerator>
#include <QSettings>
#include <QSignalBlocker>
#include <QSlider>
#include <QTimer>
#include <QSplitter>
#include <QStringList>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

enum CustomRoles {
    PathRole = Qt::UserRole,
    SearchRole,
    IsTrackRole,
    ArtistKeyRole,
    ArtistRole,
    AlbumKeyRole,
    AlbumRole,
    TitleRole
};

static QString albumKeyForTrack(const TrackInfo &track)
{
    return QString("%1\t%2").arg(track.year).arg(track.album.toCaseFolded());
}

static QString folderAlbumArtPath(const QString &trackPath)
{
    static const QStringList coverNames = {
        "cover.jpg",
        "cover.jpeg",
        "cover.png",
        "folder.jpg",
        "folder.jpeg",
        "folder.png",
        "album.jpg",
        "album.jpeg",
        "album.png",
        "front.jpg",
        "front.jpeg",
        "front.png"
    };

    QDir dir(QFileInfo(trackPath).absoluteDir());
    const QFileInfoList files = dir.entryInfoList(QDir::Files | QDir::Readable);

    for (const QString &coverName : coverNames) {
        for (const QFileInfo &file : files) {
            if (file.fileName().compare(coverName, Qt::CaseInsensitive) == 0) {
                return file.absoluteFilePath();
            }
        }
    }

    return {};
}

MainWindow::MainWindow(QWidget *parent)
    : QWidget(parent)
{
    setWindowTitle("JesterPlayer 0.9.1");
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

    chooseFolderAction->setShortcut(QKeySequence("Ctrl+O"));
    rescanAction->setShortcut(QKeySequence("Ctrl+R"));
    quitAction->setShortcut(QKeySequence("Ctrl+Q"));

    auto *editMenu = menuBar->addMenu("Edit");
    auto *focusSearchAction = editMenu->addAction("Focus Search");
    focusSearchAction->setShortcut(QKeySequence::Find);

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

    titleLabel = new QLabel("Nothing playing");
    titleLabel->setStyleSheet("font-size: 24px; font-weight: bold;");
    titleLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);

    folderLabel = new QLabel("No music folder selected yet.");
    nowPlayingLabel = new QLabel("Choose a track to start playback.");
    nowPlayingLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);

    searchEdit = new QLineEdit();
    searchEdit->setPlaceholderText("Search artist, album, title, or filename...");

    artistTree = new QTreeWidget();
    artistTree->setHeaderLabel("Artists");
    artistTree->setAlternatingRowColors(true);
    artistTree->setRootIsDecorated(false);
    artistTree->setUniformRowHeights(true);

    albumTree = new QTreeWidget();
    albumTree->setHeaderLabel("Albums");
    albumTree->setAlternatingRowColors(true);
    albumTree->setRootIsDecorated(false);
    albumTree->setUniformRowHeights(true);

    libraryTree = new QTreeWidget();
    libraryTree->setHeaderLabel("Tracks");
    libraryTree->setAlternatingRowColors(true);
    libraryTree->setRootIsDecorated(false);
    libraryTree->setUniformRowHeights(true);

    auto *libraryButtonRow = new QHBoxLayout();

    auto *chooseFolderButton = new QPushButton("Choose Music Folder");
    auto *rescanButton = new QPushButton("Rescan");

    libraryButtonRow->addWidget(chooseFolderButton);
    libraryButtonRow->addWidget(rescanButton);
    libraryButtonRow->addWidget(folderLabel, 1);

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

    auto *headerWidget = new QWidget();
    auto *headerLayout = new QHBoxLayout(headerWidget);
    headerLayout->setContentsMargins(0, 0, 0, 0);

    auto *headerLeftLayout = new QVBoxLayout();
    headerLeftLayout->addWidget(titleLabel);
    headerLeftLayout->addWidget(nowPlayingLabel);
    headerLeftLayout->addStretch();
    headerLeftLayout->addLayout(playbackRow);
    headerLeftLayout->addLayout(seekRow);

    albumArtLabel = new QLabel("Album\nArt");
    albumArtLabel->setAlignment(Qt::AlignCenter);
    albumArtLabel->setFixedSize(150, 150);
    albumArtLabel->setStyleSheet(
        "QLabel {"
        " background: palette(alternate-base);"
        " border: 1px solid palette(mid);"
        " color: palette(mid);"
        " font-weight: bold;"
        "}"
    );

    headerLayout->addLayout(headerLeftLayout, 1);
    headerLayout->addWidget(albumArtLabel);

    auto *librarySplitter = new QSplitter(Qt::Horizontal);
    librarySplitter->addWidget(artistTree);

    auto *rightSplitter = new QSplitter(Qt::Vertical);
    rightSplitter->addWidget(albumTree);
    rightSplitter->addWidget(libraryTree);
    rightSplitter->setStretchFactor(0, 1);
    rightSplitter->setStretchFactor(1, 3);

    librarySplitter->addWidget(rightSplitter);
    librarySplitter->setStretchFactor(0, 1);
    librarySplitter->setStretchFactor(1, 3);

    mainLayout->addWidget(headerWidget);
    mainLayout->addWidget(searchEdit);
    mainLayout->addLayout(libraryButtonRow);
    mainLayout->addWidget(librarySplitter, 1);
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

    connect(focusSearchAction, &QAction::triggered, this, [this](bool) {
        if (searchEdit) {
            searchEdit->setFocus();
            searchEdit->selectAll();
        }
    });

    connect(previousAction, &QAction::triggered, this, [this](bool) {
        playRelativeTrack(-1);
    });

    connect(playSelectedAction, &QAction::triggered, this, [this](bool) {
        playSelectedTrack();
    });

    connect(pauseResumeAction, &QAction::triggered, this, [this](bool) {
        togglePauseResume();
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
        QString metadataFeature;
#ifdef JESTERPLAYER_HAS_TAGLIB
        metadataFeature = "- MP3 tag reading with TagLib\n";
#else
        metadataFeature = "- MP3 metadata fallback from file paths\n";
#endif

        QMessageBox::about(
            this,
            "About JesterPlayer",
            "JesterPlayer 0.9.1\n\n"
            "A simple local MP3 library player built by Jesterace.\n\n"
            "Features:\n"
            "- Split Artist / Album / Tracks library view\n"
            "- Search filter\n"
            + metadataFeature +
            "- Qt Multimedia playback\n"
            "- Shuffle, Repeat One, seek, album art, and volume memory"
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

    connect(artistTree, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem *, QTreeWidgetItem *) {
        refreshAlbumList();
    });

    connect(albumTree, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem *, QTreeWidgetItem *) {
        refreshTrackList();
    });

    connect(previousButton, &QPushButton::clicked, this, [this]() {
        playRelativeTrack(-1);
    });

    connect(playButton, &QPushButton::clicked, this, [this]() {
        playSelectedTrack();
    });

    connect(pauseButton, &QPushButton::clicked, this, [this]() {
        togglePauseResume();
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

    qApp->installEventFilter(this);

    musicFolder = settings->value("musicFolder").toString();

    if (!musicFolder.isEmpty() && QDir(musicFolder).exists()) {
        folderLabel->setText("Remembered music folder: " + musicFolder);
        statusLabel->setText("Loading saved music folder...");

        QTimer::singleShot(250, this, [this]() {
            if (!musicFolder.isEmpty() && QDir(musicFolder).exists()) {
                scanMusicFolder(musicFolder);
            }
        });
    }
}



bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    Q_UNUSED(watched);

    if (!event || event->type() != QEvent::KeyPress) {
        return QWidget::eventFilter(watched, event);
    }

    auto *keyEvent = static_cast<QKeyEvent *>(event);

    QWidget *focused = QApplication::focusWidget();

    // Do not steal normal typing from the search box.
    if (qobject_cast<QLineEdit *>(focused)) {
        return QWidget::eventFilter(watched, event);
    }

    if (keyEvent->modifiers() == Qt::NoModifier) {
        switch (keyEvent->key()) {
        case Qt::Key_Space:
            togglePauseResume();
            return true;

        case Qt::Key_Return:
        case Qt::Key_Enter:
            playSelectedTrack();
            return true;

        case Qt::Key_N:
            playNextTrack();
            return true;

        case Qt::Key_P:
            playRelativeTrack(-1);
            return true;

        case Qt::Key_Left:
            seekRelative(-10000);
            return true;

        case Qt::Key_Right:
            seekRelative(10000);
            return true;

        default:
            break;
        }
    }

    return QWidget::eventFilter(watched, event);
}

void MainWindow::keyPressEvent(QKeyEvent *event)
{
    if (!event) {
        return;
    }

    QWidget *focused = QApplication::focusWidget();

    // Do not steal normal typing from the search box.
    if (qobject_cast<QLineEdit *>(focused)) {
        QWidget::keyPressEvent(event);
        return;
    }

    if (event->modifiers() == Qt::NoModifier) {
        switch (event->key()) {
        case Qt::Key_Space:
            togglePauseResume();
            event->accept();
            return;

        case Qt::Key_Return:
        case Qt::Key_Enter:
            playSelectedTrack();
            event->accept();
            return;

        case Qt::Key_N:
            playNextTrack();
            event->accept();
            return;

        case Qt::Key_P:
            playRelativeTrack(-1);
            event->accept();
            return;

        case Qt::Key_Left:
            seekRelative(-10000);
            event->accept();
            return;

        case Qt::Key_Right:
            seekRelative(10000);
            event->accept();
            return;

        default:
            break;
        }
    }

    QWidget::keyPressEvent(event);
}

void MainWindow::togglePauseResume()
{
    if (player->playbackState() == QMediaPlayer::PlayingState) {
        player->pause();
    } else {
        player->play();
    }
}

void MainWindow::seekRelative(qint64 deltaMs)
{
    qint64 target = player->position() + deltaMs;
    qint64 duration = player->duration();

    if (target < 0) {
        target = 0;
    }

    if (duration > 0 && target > duration) {
        target = duration;
    }

    player->setPosition(target);
}

void MainWindow::chooseMusicFolder()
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

void MainWindow::scanMusicFolder(const QString &folder)
{
    artistTree->clear();
    albumTree->clear();
    libraryTree->clear();
    libraryTracks.clear();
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

    normalizeAlbumArtists(tracks);

    std::sort(tracks.begin(), tracks.end(), trackLessThan);

    libraryTracks = tracks;
    refreshLibraryViews();
}

QString MainWindow::selectedArtistKey() const
{
    QTreeWidgetItem *item = artistTree ? artistTree->currentItem() : nullptr;

    return item ? item->data(0, ArtistKeyRole).toString() : QString();
}

QString MainWindow::selectedAlbumKey() const
{
    QTreeWidgetItem *item = albumTree ? albumTree->currentItem() : nullptr;

    return item ? item->data(0, AlbumKeyRole).toString() : QString();
}

bool MainWindow::trackMatchesSearch(const TrackInfo &track) const
{
    QString searchText;

    if (searchEdit) {
        searchText = searchEdit->text().trimmed();
    }

    return searchText.isEmpty()
        || track.searchText.contains(searchText, Qt::CaseInsensitive)
        || trackDisplayName(track).contains(searchText, Qt::CaseInsensitive);
}

void MainWindow::refreshLibraryViews()
{
    QString preferredArtistKey = selectedArtistKey();
    QString preferredAlbumKey = selectedAlbumKey();

    if (preferredArtistKey.isEmpty() && settings) {
        preferredArtistKey = settings->value("lastArtistKey").toString();
    }

    if (preferredAlbumKey.isEmpty() && settings) {
        preferredAlbumKey = settings->value("lastAlbumKey").toString();
    }

    {
        QSignalBlocker artistBlocker(artistTree);
        artistTree->clear();

        QString currentArtistKey;
        QTreeWidgetItem *preferredArtistItem = nullptr;
        QTreeWidgetItem *firstArtistItem = nullptr;
        int shownTracks = 0;

        for (const TrackInfo &track : libraryTracks) {
            if (!trackMatchesSearch(track)) {
                continue;
            }

            shownTracks++;

            QString artistKey = track.albumArtist.toCaseFolded();

            if (artistKey == currentArtistKey) {
                continue;
            }

            auto *artistItem = new QTreeWidgetItem(artistTree);
            artistItem->setText(0, track.albumArtist);
            artistItem->setData(0, ArtistKeyRole, artistKey);
            artistItem->setData(0, ArtistRole, track.albumArtist);
            artistItem->setData(0, IsTrackRole, false);

            if (!firstArtistItem) {
                firstArtistItem = artistItem;
            }

            if (artistKey == preferredArtistKey) {
                preferredArtistItem = artistItem;
            }

            currentArtistKey = artistKey;
        }

        artistTree->setCurrentItem(preferredArtistItem ? preferredArtistItem : firstArtistItem);

        QString searchText = searchEdit ? searchEdit->text().trimmed() : QString();

        if (searchText.isEmpty()) {
            statusLabel->setText(QString("Found %1 MP3 file(s).").arg(libraryTracks.size()));
        } else {
            statusLabel->setText(QString("Showing %1 of %2 track(s).").arg(shownTracks).arg(libraryTracks.size()));
        }
    }

    refreshAlbumList(preferredAlbumKey);
}

void MainWindow::refreshAlbumList(const QString &preferredAlbumKey)
{
    QString artistKey = selectedArtistKey();

    {
        QSignalBlocker albumBlocker(albumTree);
        albumTree->clear();

        if (artistKey.isEmpty()) {
            refreshTrackList();
            return;
        }

        QString currentAlbumKey;
        QTreeWidgetItem *preferredAlbumItem = nullptr;
        QTreeWidgetItem *firstAlbumItem = nullptr;

        for (const TrackInfo &track : libraryTracks) {
            if (track.albumArtist.toCaseFolded() != artistKey || !trackMatchesSearch(track)) {
                continue;
            }

            QString albumKey = albumKeyForTrack(track);

            if (albumKey == currentAlbumKey) {
                continue;
            }

            auto *albumItem = new QTreeWidgetItem(albumTree);
            albumItem->setText(0, albumDisplayName(track));
            albumItem->setData(0, AlbumKeyRole, albumKey);
            albumItem->setData(0, AlbumRole, albumDisplayName(track));
            albumItem->setData(0, IsTrackRole, false);

            if (!firstAlbumItem) {
                firstAlbumItem = albumItem;
            }

            if (albumKey == preferredAlbumKey) {
                preferredAlbumItem = albumItem;
            }

            currentAlbumKey = albumKey;
        }

        albumTree->setCurrentItem(preferredAlbumItem ? preferredAlbumItem : firstAlbumItem);
    }

    refreshTrackList();
}

void MainWindow::refreshTrackList()
{
    QString artistKey = selectedArtistKey();
    QString albumKey = selectedAlbumKey();
    QString preferredTrackPath = settings ? settings->value("lastTrackPath").toString() : QString();
    QTreeWidgetItem *preferredTrackItem = nullptr;

    libraryTree->clear();
    trackItems.clear();

    if (artistKey.isEmpty() || albumKey.isEmpty()) {
        return;
    }

    for (const TrackInfo &track : libraryTracks) {
        if (track.albumArtist.toCaseFolded() != artistKey
            || albumKeyForTrack(track) != albumKey
            || !trackMatchesSearch(track)) {
            continue;
        }

        auto *trackItem = new QTreeWidgetItem(libraryTree);
        trackItem->setText(0, trackDisplayName(track));
        trackItem->setToolTip(0, track.path);
        trackItem->setData(0, PathRole, track.path);
        trackItem->setData(0, SearchRole, track.searchText);
        trackItem->setData(0, IsTrackRole, true);
        trackItem->setData(0, ArtistKeyRole, track.albumArtist.toCaseFolded());
        trackItem->setData(0, ArtistRole, track.albumArtist);
        trackItem->setData(0, AlbumKeyRole, albumKeyForTrack(track));
        trackItem->setData(0, AlbumRole, albumDisplayName(track));
        trackItem->setData(0, TitleRole, track.title);

        trackItems.push_back(trackItem);

        if (!preferredTrackPath.isEmpty() && track.path == preferredTrackPath) {
            preferredTrackItem = trackItem;
        }
    }

    if (!trackItems.isEmpty()) {
        libraryTree->setCurrentItem(preferredTrackItem ? preferredTrackItem : trackItems.first());
    }
}

bool MainWindow::isTrackItem(QTreeWidgetItem *item) const
{
    return item && item->data(0, IsTrackRole).toBool();
}

QTreeWidgetItem *MainWindow::firstVisibleTrackUnder(QTreeWidgetItem *root) const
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

QTreeWidgetItem *MainWindow::firstVisibleTrack() const
{
    for (QTreeWidgetItem *item : trackItems) {
        if (item && !item->isHidden()) {
            return item;
        }
    }

    return nullptr;
}

QTreeWidgetItem *MainWindow::selectedPlayableTrack() const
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

void MainWindow::applySearchFilter()
{
    refreshLibraryViews();
}

QVector<QTreeWidgetItem *> MainWindow::visibleTrackItems() const
{
    QVector<QTreeWidgetItem *> visible;

    for (QTreeWidgetItem *item : trackItems) {
        if (item && !item->isHidden()) {
            visible.push_back(item);
        }
    }

    return visible;
}

void MainWindow::replayCurrentTrack()
{
    QTreeWidgetItem *current = libraryTree->currentItem();

    if (!isTrackItem(current) || current->isHidden()) {
        current = selectedPlayableTrack();
    }

    if (current) {
        playTrackItem(current);
    }
}

void MainWindow::playRandomVisibleTrack()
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

void MainWindow::playNextTrack()
{
    if (shuffleCheck && shuffleCheck->isChecked()) {
        playRandomVisibleTrack();
    } else {
        playRelativeTrack(1);
    }
}

void MainWindow::playSelectedTrack()
{
    QTreeWidgetItem *item = selectedPlayableTrack();

    if (!item) {
        QMessageBox::information(this, "No track selected", "Select a track first.");
        return;
    }

    playTrackItem(item);
}

void MainWindow::playRelativeTrack(int offset)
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

void MainWindow::playTrackItem(QTreeWidgetItem *item)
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

    if (settings) {
        settings->setValue("lastArtistKey", item->data(0, ArtistKeyRole).toString());
        settings->setValue("lastAlbumKey", item->data(0, AlbumKeyRole).toString());
        settings->setValue("lastTrackPath", path);
    }

    positionSlider->setValue(0);
    positionLabel->setText("0:00");
    durationLabel->setText("0:00");
    durationMs = 0;

    player->setSource(QUrl::fromLocalFile(path));
    player->play();

    QString artist = item->data(0, ArtistRole).toString();
    QString album = item->data(0, AlbumRole).toString();
    QString title = item->data(0, TitleRole).toString();

    if (title.isEmpty()) {
        title = item->text(0);
    }

    titleLabel->setText(title);

    if (!artist.isEmpty() && !album.isEmpty()) {
        nowPlayingLabel->setText(artist + " - " + album);
    } else {
        nowPlayingLabel->setText("Now playing");
    }

    if (albumArtLabel) {
        QPixmap coverArt;
        QByteArray coverArtData = readEmbeddedAlbumArt(path);
        bool hasCoverArt = !coverArtData.isEmpty() && coverArt.loadFromData(coverArtData);

        if (!hasCoverArt) {
            const QString coverArtPath = folderAlbumArtPath(path);

            if (!coverArtPath.isEmpty()) {
                hasCoverArt = coverArt.load(coverArtPath);
            }
        }

        if (hasCoverArt) {
            albumArtLabel->setText(QString());
            albumArtLabel->setPixmap(coverArt.scaled(
                albumArtLabel->size(),
                Qt::KeepAspectRatio,
                Qt::SmoothTransformation
            ));
        } else {
            albumArtLabel->setPixmap(QPixmap());
            albumArtLabel->setText("Album\nArt");
        }
    }

    statusLabel->setText("Playing.");
}
