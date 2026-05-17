#pragma once

#include <QString>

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

QString formatTime(qint64 ms);
QString albumDisplayName(const TrackInfo &track);
QString trackDisplayName(const TrackInfo &track);
TrackInfo readTrackInfo(const QString &path, const QString &baseFolder);
bool trackLessThan(const TrackInfo &a, const TrackInfo &b);
