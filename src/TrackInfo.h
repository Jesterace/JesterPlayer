#pragma once

#include <QByteArray>
#include <QVector>
#include <QString>
#include <QtGlobal>

struct TrackInfo {
    QString path;
    QString relativePath;

    // Per-track artist from the MP3 tag.
    QString artist;

    // Artist used for library grouping.
    // Usually Album Artist, falling back to Artist.
    QString albumArtist;

    QString album;
    QString title;
    unsigned int track = 0;
    unsigned int year = 0;
    QString searchText;
};

QString formatTime(qint64 ms);
QString albumDisplayName(const TrackInfo &track);
QString trackDisplayName(const TrackInfo &track);
TrackInfo readTrackInfo(const QString &path, const QString &baseFolder);
QByteArray readEmbeddedAlbumArt(const QString &path);
void normalizeAlbumArtists(QVector<TrackInfo> &tracks);
bool trackLessThan(const TrackInfo &a, const TrackInfo &b);
