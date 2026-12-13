#include "lyriccontroller.h"
#include "../debug.h"

#include <algorithm>
#include <iostream>
#include <utility>

LyricController::LyricController(int _interval, int _positionUpdateInterval) :
    QObject(),
    timer(new QTimer(this)),
    metadataListener(new MetadataListener()),
    playbackStatusListener(new PlaybackStatusListener()),
    foundPlayerListener(new FoundPlayerListener()),
    interval(std::max(1, _interval)),
    positionUpdateInterval(
        std::max(1, _positionUpdateInterval / std::max(1, _interval)))
{
    // 由 LyricController 统一管理 Listener 的生命周期
    metadataListener->setParent(this);
    playbackStatusListener->setParent(this);
    foundPlayerListener->setParent(this);

    if (!musicfoxManager.connect_dbus())
    {
        DEBUG("connect to dbus failed");
        return;
    }

    DEBUG("launching listener");

    musicfoxManager.add_listener(metadataListener);
    musicfoxManager.add_listener(playbackStatusListener);
    musicfoxManager.add_listener(foundPlayerListener);

    connect(timer, &QTimer::timeout,
            this, &LyricController::tick);

    connect(metadataListener, &MetadataListener::metadataChanged,
            this, &LyricController::changeMetadata);

    connect(playbackStatusListener, &PlaybackStatusListener::playbackStatusChanged,
            this, &LyricController::playbackStatusChange);

    connect(foundPlayerListener, &FoundPlayerListener::foundPlayer,
            this, &LyricController::foundPlayer);

    timer->setInterval(interval);
    timer->start();
}

LyricController::~LyricController()
{
    timer->stop();

    QObject::disconnect(timer, nullptr, this, nullptr);
    QObject::disconnect(metadataListener, nullptr, this, nullptr);
    QObject::disconnect(playbackStatusListener, nullptr, this, nullptr);
    QObject::disconnect(foundPlayerListener, nullptr, this, nullptr);

    musicfoxManager.close();
    DEBUG("close controller");
}

void LyricController::foundPlayer()
{
    DCODE(std::cout << "found musicfox" << std::endl);

    changeMetadata(musicfoxManager.metadata());

    const std::string status = musicfoxManager.playback_status();

    if (status == "Playing")
    {
        playbackStatusChange(PlaybackStatusListener::Playing);
    }
    else if (status == "Paused")
    {
        playbackStatusChange(PlaybackStatusListener::Paused);
    }
}

void LyricController::tick()
{
    musicfoxManager.listen(1);

    if (!init && !playing)
    {
        return;
    }

    init = false;
    const int64_t previousPosition = position;
    position += static_cast<int64_t>(interval) * 1000;

    // 先直接从 mpris 里拿进度, 本地模拟跑钟有点不准确
    // if (positionCount++ % positionUpdateInterval == 0)
    {
        const int64_t currentPosition = musicfoxManager.position();

        if (currentPosition == -1)
        {
            playbackStatusChange(PlaybackStatusListener::Paused);
            return;
        }

        position = currentPosition;
    }

    const auto currentLyric = lyric.get_lyric(position);
    if (positionCount == 1 ||
        currentLyric != lyric.get_lyric(previousPosition))
    {
        emit lyricChanged(lyric.get_lyric_info(position));
    }
}

void LyricController::changeMetadata(MprisMetadata metadata)
{
    if (this->metadata.xesam_as_text != metadata.xesam_as_text)
    {
        lyric.rebuild_from(metadata.xesam_as_text);
    }

    this->metadata = std::move(metadata);
    position = 0;
    positionCount = 0;
}

void LyricController::playbackStatusChange(
    PlaybackStatusListener::PlaybackStatus status)
{
    switch (status)
    {
        case PlaybackStatusListener::Playing:
            playing = true;
            emit play();
            break;

        case PlaybackStatusListener::Paused:
            playing = false;
            emit pause();
            break;

        default:
            break;
    }
}