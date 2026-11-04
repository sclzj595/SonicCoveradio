#include "domain/PlaybackEventBus.h"

void PlaybackEventBus::publishPlayRequested(const Song& song)
{
    emit playbackRequested({song});
}

void PlaybackEventBus::publishPlaybackStarted(quint64 sessionId, const Song& song, const PlaybackUrl& url)
{
    emit playbackStarted({sessionId, song, url});
}

void PlaybackEventBus::publishPlaybackPaused(quint64 sessionId, qint64 posMs)
{
    emit playbackPaused({sessionId, posMs});
}

void PlaybackEventBus::publishPlaybackResumed(quint64 sessionId, qint64 posMs)
{
    emit playbackResumed({sessionId, posMs});
}

void PlaybackEventBus::publishProgress(quint64 sessionId, double cur, double dur, bool playing)
{
    emit playbackProgress({sessionId, cur, dur, playing});
}

void PlaybackEventBus::publishPlaybackFinished(quint64 sessionId)
{
    emit playbackFinished({sessionId});
}

void PlaybackEventBus::publishPlaybackError(quint64 sessionId, const PlaybackError& error)
{
    emit playbackError({sessionId, error});
}

void PlaybackEventBus::publishRetry(quint64 sessionId, int count, AudioQuality q)
{
    emit playbackRetry({sessionId, count, q});
}

void PlaybackEventBus::publishSessionDestroyed(quint64 sessionId, PlaybackSessionState state)
{
    emit sessionDestroyed({sessionId, state});
}

void PlaybackEventBus::publishStateChanged(PlaybackState from, PlaybackState to)
{
    emit stateMachineChanged({from, to});
}
