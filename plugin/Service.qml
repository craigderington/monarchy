import QtQuick
import Quickshell
import Quickshell.Io
import Quickshell.Wayland

Item {
    id: root
    readonly property string home: Quickshell.env("HOME")
    property var choices: ({})
    property bool pending: false
    property string error: ""

    // One reader resolves physical identities, duplicate displays and missing
    // files for both the picker and the desktop. No process stays running.
    function refresh() {
        if (reader.running) pending = true
        else reader.running = true
    }
    Process {
        id: reader
        command: [root.home + "/.local/bin/omawalls", "list", "--json"]
        stdout: StdioCollector {
            onStreamFinished: {
                try {
                    const data = JSON.parse(text)
                    const next = {}
                    for (const output of data.monitors)
                        if (output.pinned) next[output.name] = output
                    root.choices = next
                    root.error = ""
                } catch (e) {
                    root.choices = {}
                    root.error = "Unable to load wallpapers"
                }
            }
        }
        onExited: {
            if (root.pending) {
                root.pending = false
                Qt.callLater(root.refresh)
            }
        }
    }

    FileView {
        path: root.home + "/.local/state/omawalls/wallpapers.json"
        watchChanges: true
        printErrors: false
        onFileChanged: { reload(); update.restart() }
    }
    FileView {
        path: root.home + "/.local/state/omarchy/current/theme.name"
        watchChanges: true
        printErrors: false
        onFileChanged: { reload(); update.restart() }
    }
    Connections {
        target: Quickshell
        function onScreensChanged() { update.restart() }
    }
    Timer { id: update; interval: 100; onTriggered: root.refresh() }
    Component.onCompleted: update.start()

    IpcHandler {
        target: "omawalls"
        function refresh(): void { root.refresh() }
        function status(): string {
            const screens = {}
            for (const pane of panels.instances)
                screens[pane.modelData.name] = pane.wall ? (pane.ready ? pane.wall.path : "loading") : ""
            return JSON.stringify({screens: screens, error: root.error})
        }
    }

    // The bottom layer is above Omarchy's shared wallpaper and below apps.
    // An empty input region preserves desktop clicks and drag gestures.
    Variants {
        id: panels
        model: Quickshell.screens
        PanelWindow {
            id: pane
            required property var modelData
            readonly property var wall: root.choices[modelData.name] || null
            readonly property bool ready: media.item ? media.item.ready : false
            screen: modelData
            // Mapping a panel sets its output scale, which can restart image
            // loading on HiDPI screens. Unmapping it while loading resets the
            // scale and repeats that cycle. Keep the surface mapped throughout.
            visible: !!wall
            anchors { left: true; right: true; top: true; bottom: true }
            exclusionMode: ExclusionMode.Ignore
            WlrLayershell.layer: WlrLayer.Bottom
            WlrLayershell.namespace: "omawalls"
            WlrLayershell.keyboardFocus: WlrKeyboardFocus.None
            color: "transparent"
            mask: Region {}
            Loader {
                id: media
                anchors.fill: parent
                active: !!pane.wall
                sourceComponent: pane.wall && pane.wall.video ? movie : still
            }
            Component {
                id: still
                Image {
                    readonly property bool ready: status === Image.Ready
                    source: pane.wall ? pane.wall.url : ""
                    sourceSize: pane.wall ? Qt.size(pane.wall.pixelsWide, pane.wall.pixelsHigh) : Qt.size(0, 0)
                    asynchronous: true
                    retainWhileLoading: true
                    cache: false
                    fillMode: Image.PreserveAspectCrop
                }
            }
            Component {
                id: movie
                WallpaperVideo { source: pane.wall ? pane.wall.url : "" }
            }
        }
    }
}
