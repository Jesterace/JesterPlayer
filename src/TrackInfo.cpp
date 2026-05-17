#include "TrackInfo.h"

#include <QDir>
#include <QFileInfo>
#include <QStringList>

#include <fileref.h>
#include <tag.h>
#include <tstring.h>

static QString tagToQString(const TagLib::String &value)
{
    return QString::fromUtf8(value.toCString(true)).trimmed();
}

QString formatTime(qint64 ms)
{
    qint64 totalSeconds = ms / 1000;
    qint64 minutes = totalSeconds / 60;
    qint64 seconds = totalSeconds % 60;

    return QString("%1:%2")
        .arg(minutes)
        .arg(seconds, 2, 10, QChar('0'));
}

QString albumDisplayName(const TrackInfo &track)
{
    if (track.year > 0 && track.album != "Unknown Album") {
        return QString("%1 - %2").arg(track.year).arg(track.album);
    }

    return track.album;
}

QString trackDisplayName(const TrackInfo &track)
{
    if (track.track > 0) {
        return QString("%1. %2")
            .arg(track.track, 2, 10, QChar('0'))
            .arg(track.title);
    }

    return track.title;
}

TrackInfo readTrackInfo(const QString &path, const QString &baseFolder)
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

bool trackLessThan(const TrackInfo &a, const TrackInfo &b)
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
