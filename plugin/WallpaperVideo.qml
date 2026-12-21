import QtQuick
import QtMultimedia

Video {
    readonly property bool ready: playbackState === MediaPlayer.PlayingState
    fillMode: VideoOutput.PreserveAspectCrop
    muted: true
    loops: MediaPlayer.Infinite
    onSourceChanged: if (source.toString()) play()
}
