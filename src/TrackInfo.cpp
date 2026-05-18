#include "TrackInfo.h"

#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QSet>
#include <QStringList>

#ifdef JESTERPLAYER_HAS_TAGLIB
#include <attachedpictureframe.h>
#include <fileref.h>
#include <id3v2tag.h>
#include <mpegfile.h>
#include <tag.h>
#include <tbytevector.h>
#include <tpropertymap.h>
#include <tstring.h>
#include <tstringlist.h>
#endif

#include <algorithm>

#ifdef JESTERPLAYER_HAS_TAGLIB
static QString tagToQString(const TagLib::String &value)
{
    return QString::fromUtf8(value.toCString(true)).trimmed();
}

static QString firstProperty(const TagLib::PropertyMap &properties, const char *key)
{
    auto it = properties.find(TagLib::String(key));

    if (it == properties.end() || it->second.isEmpty()) {
        return {};
    }

    return tagToQString(it->second.front());
}

static QString albumArtistFromProperties(const TagLib::PropertyMap &properties)
{
    QString value;

    value = firstProperty(properties, "ALBUMARTIST");
    if (!value.isEmpty()) {
        return value;
    }

    value = firstProperty(properties, "ALBUM ARTIST");
    if (!value.isEmpty()) {
        return value;
    }

    value = firstProperty(properties, "ALBUM_ARTIST");
    if (!value.isEmpty()) {
        return value;
    }

    return {};
}
#endif

static bool artistStartsWithCandidate(const QString &artist, const QString &candidate)
{
    QString a = artist.trimmed().toCaseFolded();
    QString c = candidate.trimmed().toCaseFolded();

    if (a.isEmpty() || c.isEmpty()) {
        return false;
    }

    if (a == c) {
        return true;
    }

    QStringList separators = {
        "/",
        ",",
        " feat",
        " ft",
        " featuring"
    };

    for (const QString &separator : separators) {
        if (a.startsWith(c + separator)) {
            return true;
        }
    }

    return false;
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
    info.albumArtist = "Unknown Artist";
    info.album = fileInfo.dir().dirName();
    if (info.album.isEmpty()) {
        info.album = "Unknown Album";
    }
    info.title = fileInfo.completeBaseName();

#ifdef JESTERPLAYER_HAS_TAGLIB
    QByteArray pathBytes = path.toUtf8();
    TagLib::FileRef file(pathBytes.constData());

    if (!file.isNull() && file.tag()) {
        TagLib::Tag *tag = file.tag();

        QString artist = tagToQString(tag->artist());
        QString album = tagToQString(tag->album());
        QString title = tagToQString(tag->title());
        QString albumArtist;

        if (file.file()) {
            albumArtist = albumArtistFromProperties(file.file()->properties());
        }

        if (!artist.isEmpty()) {
            info.artist = artist;
        }

        if (!albumArtist.isEmpty()) {
            info.albumArtist = albumArtist;
        } else {
            info.albumArtist = info.artist;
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
#endif

    info.searchText = QString("%1\n%2\n%3\n%4\n%5\n%6")
        .arg(info.albumArtist)
        .arg(info.artist)
        .arg(info.album)
        .arg(info.title)
        .arg(info.relativePath)
        .arg(info.path);

    return info;
}

QByteArray readEmbeddedAlbumArt(const QString &path)
{
#ifdef JESTERPLAYER_HAS_TAGLIB
    QByteArray pathBytes = path.toUtf8();
    TagLib::MPEG::File file(pathBytes.constData(), false);

    if (!file.isValid()) {
        return {};
    }

    TagLib::ID3v2::Tag *tag = file.ID3v2Tag(false);

    if (!tag) {
        return {};
    }

    QByteArray firstPicture;
    const TagLib::ID3v2::FrameList frames = tag->frameList("APIC");

    for (TagLib::ID3v2::Frame *frame : frames) {
        auto *pictureFrame = dynamic_cast<TagLib::ID3v2::AttachedPictureFrame *>(frame);

        if (!pictureFrame) {
            continue;
        }

        TagLib::ByteVector picture = pictureFrame->picture();

        if (picture.isEmpty()) {
            continue;
        }

        QByteArray data(picture.data(), static_cast<int>(picture.size()));

        if (pictureFrame->type() == TagLib::ID3v2::AttachedPictureFrame::FrontCover) {
            return data;
        }

        if (firstPicture.isEmpty()) {
            firstPicture = data;
        }
    }

    return firstPicture;
#else
    Q_UNUSED(path);
    return {};
#endif
}

void normalizeAlbumArtists(QVector<TrackInfo> &tracks)
{
    QHash<QString, QVector<int>> albumGroups;

    for (int i = 0; i < tracks.size(); ++i) {
        const TrackInfo &track = tracks.at(i);

        QString key = QString("%1\t%2")
            .arg(track.album.toCaseFolded())
            .arg(track.year);

        albumGroups[key].push_back(i);
    }

    for (const QVector<int> &indexes : albumGroups) {
        if (indexes.size() < 2) {
            continue;
        }

        QVector<QString> candidates;
        QSet<QString> seen;

        for (int index : indexes) {
            QString candidate = tracks[index].artist.trimmed();
            QString candidateKey = candidate.toCaseFolded();

            if (candidate.isEmpty() || candidate == "Unknown Artist") {
                continue;
            }

            if (!seen.contains(candidateKey)) {
                seen.insert(candidateKey);
                candidates.push_back(candidate);
            }
        }

        std::sort(candidates.begin(), candidates.end(), [](const QString &a, const QString &b) {
            if (a.length() != b.length()) {
                return a.length() < b.length();
            }

            return QString::localeAwareCompare(a, b) < 0;
        });

        for (const QString &candidate : candidates) {
            bool matchesAllTracks = true;

            for (int index : indexes) {
                if (!artistStartsWithCandidate(tracks[index].artist, candidate)) {
                    matchesAllTracks = false;
                    break;
                }
            }

            if (matchesAllTracks) {
                for (int index : indexes) {
                    tracks[index].albumArtist = candidate;
                }

                break;
            }
        }
    }
}

bool trackLessThan(const TrackInfo &a, const TrackInfo &b)
{
    int artistCompare = QString::localeAwareCompare(a.albumArtist.toCaseFolded(), b.albumArtist.toCaseFolded());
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
