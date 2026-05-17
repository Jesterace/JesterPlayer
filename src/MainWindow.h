#pragma once

#include "TrackInfo.h"

#include <QVector>
#include <QString>
#include <QWidget>

class QAudioOutput;
class QEvent;
class QCheckBox;
class QKeyEvent;
class QLabel;
class QLineEdit;
class QMediaPlayer;
class QSettings;
class QSlider;
class QTreeWidget;
class QTreeWidgetItem;

class MainWindow : public QWidget
{
public:
    explicit MainWindow(QWidget *parent = nullptr);

protected:
    void keyPressEvent(QKeyEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    QSettings *settings = nullptr;
    QLabel *titleLabel = nullptr;
    QLabel *folderLabel = nullptr;
    QLabel *statusLabel = nullptr;
    QLabel *nowPlayingLabel = nullptr;
    QLabel *albumArtLabel = nullptr;
    QLabel *positionLabel = nullptr;
    QLabel *durationLabel = nullptr;
    QLineEdit *searchEdit = nullptr;
    QTreeWidget *artistTree = nullptr;
    QTreeWidget *albumTree = nullptr;
    QTreeWidget *libraryTree = nullptr;
    QCheckBox *shuffleCheck = nullptr;
    QCheckBox *repeatOneCheck = nullptr;
    QSlider *volumeSlider = nullptr;
    QSlider *positionSlider = nullptr;
    QMediaPlayer *player = nullptr;
    QAudioOutput *audioOutput = nullptr;
    QVector<TrackInfo> libraryTracks;
    QVector<QTreeWidgetItem *> trackItems;
    QString musicFolder;
    qint64 durationMs = 0;
    bool userSeeking = false;

    void chooseMusicFolder();
    void scanMusicFolder(const QString &folder);
    QString selectedArtistKey() const;
    QString selectedAlbumKey() const;
    bool trackMatchesSearch(const TrackInfo &track) const;
    void refreshLibraryViews();
    void refreshAlbumList(const QString &preferredAlbumKey = QString());
    void refreshTrackList();
    bool isTrackItem(QTreeWidgetItem *item) const;
    QTreeWidgetItem *firstVisibleTrackUnder(QTreeWidgetItem *root) const;
    QTreeWidgetItem *firstVisibleTrack() const;
    QTreeWidgetItem *selectedPlayableTrack() const;
    void applySearchFilter();
    QVector<QTreeWidgetItem *> visibleTrackItems() const;
    void replayCurrentTrack();
    void playRandomVisibleTrack();
    void togglePauseResume();
    void seekRelative(qint64 deltaMs);
    void playNextTrack();
    void playSelectedTrack();
    void playRelativeTrack(int offset);
    void playTrackItem(QTreeWidgetItem *item);
};
