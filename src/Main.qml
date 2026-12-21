import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1060
    height: 500
    minimumWidth: 530
    minimumHeight: 330
    visible: true
    title: qsTr("Monitor Wallpapers")
    color: theme.background
    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    // qmllint disable missing-property
    readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft
    // qmllint enable missing-property
    readonly property color dim: Qt.tint(theme.background, Qt.alpha(theme.foreground, 0.72))
    readonly property color line: Qt.tint(theme.background, Qt.alpha(theme.foreground, 0.28))
    readonly property int pad: Math.max(18, Math.min(48, width * 0.045))
    readonly property bool rowLayout: backend.monitors.every(m => m.top < 0.01)
    property string selected: ""
    property string openedTheme: ""
    readonly property var display: backend.monitors.find(m => m.identity === selected) || null
    readonly property bool picking: !!display && openedTheme === backend.themeName
    property int cursor: 0
    property bool navigating: false
    property var history: []
    property var future: []

    function openDisplay(index) {
        if (!backend.monitors[index]) return
        cursor = index
        openedTheme = backend.themeName
        selected = backend.monitors[index].identity
        gallery.currentIndex = Math.max(0, backend.wallpapers.findIndex(w => w.path === display.path))
        gallery.positionViewAtIndex(gallery.currentIndex, GridView.Contain)
    }
    function apply(path) {
        if (!picking) return
        const action = { id: selected, theme: openedTheme, before: display.pinned ? display.path : "", after: path }
        if (backend.choose(selected, openedTheme, path)) {
            if (action.before !== path) {
                history = history.concat([action]).slice(-50)
                future = []
            }
            selected = ""
        }
    }
    function travel(redo) {
        const stack = redo ? future : history
        const entry = stack[stack.length-1]
        if (!entry || entry.theme !== backend.themeName) return
        if (!backend.choose(entry.id, entry.theme, redo ? entry.after : entry.before)) return
        if (redo) { future = stack.slice(0,-1); history = history.concat([entry]) }
        else { history = stack.slice(0,-1); future = future.concat([entry]) }
    }
    function move(step) {
        navigating = true
        if (picking) {
            gallery.currentIndex = Math.max(0, Math.min(gallery.count-1, gallery.currentIndex + step))
            gallery.positionViewAtIndex(gallery.currentIndex, GridView.Contain)
        } else cursor = Math.max(0, Math.min(backend.monitors.length-1, cursor + step))
    }
    function activate() {
        if (!picking) openDisplay(cursor)
        else if (gallery.currentItem && gallery.currentItem.enabled) apply(backend.wallpapers[gallery.currentIndex].path)
    }
    Connections {
        target: backend
        function onChanged() {
            if (!win.picking) win.selected = ""
            if (win.history.length && win.history[0].theme !== backend.themeName) {
                win.history = []
                win.future = []
            }
            if (win.cursor >= backend.monitors.length) win.cursor = 0
        }
    }
    Shortcut { sequence: "?"; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Q"; onActivated: win.close() }
    Shortcut { sequence: "Escape"; enabled: !help.visible; onActivated: win.picking ? win.selected = "" : win.close() }
    Shortcut { sequence: "Space"; enabled: !help.visible; onActivated: win.activate() }
    Shortcut { sequence: "Return"; enabled: !help.visible; onActivated: win.activate() }
    Shortcut { sequence: "Left"; enabled: !help.visible; onActivated: win.move(win.picking && win.rtl ? 1 : -1) }
    Shortcut { sequence: "Right"; enabled: !help.visible; onActivated: win.move(win.picking && win.rtl ? -1 : 1) }
    Shortcut { sequence: "Up"; enabled: !help.visible; onActivated: win.move(win.picking ? -gallery.columns : -1) }
    Shortcut { sequence: "Down"; enabled: !help.visible; onActivated: win.move(win.picking ? gallery.columns : 1) }
    Shortcut { sequence: "R"; enabled: win.picking && !help.visible; onActivated: win.apply("") }
    Shortcut { sequences: [StandardKey.Undo]; enabled: !help.visible; onActivated: win.travel(false) }
    Shortcut { sequences: [StandardKey.Redo]; enabled: !help.visible; onActivated: win.travel(true) }

    component Caption: Text {
        color: theme.foreground
        textFormat: Text.PlainText
        font.pixelSize: 14
        elide: Text.ElideRight
        verticalAlignment: Text.AlignVCenter
    }
    component Action: Rectangle {
        id: action
        property alias label: caption.text
        signal clicked()
        height: 36
        implicitWidth: caption.implicitWidth + 26
        color: pointer.containsMouse ? Qt.alpha(theme.accent, 0.14) : "transparent"
        border.color: pointer.containsMouse ? theme.accent : win.line
        radius: theme.radius
        Caption { id: caption; anchors.centerIn: parent; font.weight: Font.Medium }
        MouseArea {
            id: pointer
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: action.clicked()
        }
    }

    Item {
        anchors.fill: parent
        anchors.leftMargin: win.pad
        anchors.rightMargin: win.pad
        LayoutMirroring.enabled: win.rtl
        LayoutMirroring.childrenInherit: true

        RowLayout {
            id: heading
            anchors.left: parent.left
            anchors.right: parent.right
            y: Math.min(34, win.height * 0.05)
            spacing: 14
            Action {
                visible: win.picking
                label: win.rtl ? "→" : "←"
                objectName: "back"
                Accessible.name: qsTr("Back")
                onClicked: win.selected = ""
            }
            Caption {
                Layout.fillWidth: true
                font.pixelSize: win.width < 700 ? 19 : 24
                font.weight: Font.DemiBold
                text: win.picking ? (win.display.model ? win.display.model + "  ·  " + win.display.name : win.display.name) : qsTr("Choose a display")
            }
            Row {
                visible: !win.picking && !!backend.themeName
                spacing: 5
                Repeater {
                    model: [theme.accent, theme.colors.cyan, theme.colors.blue]
                    delegate: Rectangle {
                        required property color modelData
                        width: 11; height: 11; radius: 6; color: modelData
                    }
                }
            }
            Caption {
                visible: !win.picking
                Layout.maximumWidth: win.width * 0.4
                font.weight: Font.Medium
                text: backend.themeName.split("-").map(s => s.charAt(0).toUpperCase() + s.slice(1)).join(" ")
            }
            Action {
                objectName: "reset"
                visible: win.picking
                label: win.picking && !win.display.pinned ? qsTr("✓ Follow Omarchy") : qsTr("Follow Omarchy")
                onClicked: win.apply("")
            }
        }

        Caption {
            id: message
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 10
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            color: theme.colors.red
            text: backend.error || (backend.serviceUnavailable ? qsTr("Check the local.omawalls service in Omarchy.") : "")
        }
        Item {
            id: area
            anchors.top: heading.bottom
            anchors.topMargin: Math.min(25, win.height * 0.05)
            anchors.bottom: message.top
            anchors.bottomMargin: 8
            width: parent.width

            Item {
                id: map
                visible: !win.picking
                anchors.centerIn: parent
                readonly property int extra: win.rowLayout ? 75 : 0
                width: Math.min(area.width + 16, Math.max(1, area.height - extra) * backend.ratio)
                height: width / backend.ratio + extra
                // The desktop retains its physical direction in every language.
                LayoutMirroring.enabled: false
                LayoutMirroring.childrenInherit: true
                Repeater {
                    model: backend.monitors
                    delegate: Item {
                        id: monitor
                        required property var modelData
                        required property int index
                        objectName: "monitor" + index
                        readonly property bool hot: hit.containsMouse || (win.navigating && win.cursor === index)
                        x: modelData.left * map.width + 8
                        y: modelData.top * (map.height - map.extra) + 7
                        width: Math.max(1, modelData.wide * map.width - 16)
                        height: Math.max(1, modelData.high * (map.height - map.extra) - 14) + map.extra
                        Rectangle {
                            id: frame
                            width: parent.width
                            height: parent.height - map.extra
                            color: theme.background
                            radius: theme.radius
                            border.width: 2
                            border.color: monitor.hot ? theme.accent : win.line
                            Image {
                                anchors.fill: parent
                                anchors.margins: monitor.width < 140 ? 4 : 6
                                source: monitor.modelData.preview
                                sourceSize: Qt.size(900, 520)
                                asynchronous: true
                                fillMode: Image.PreserveAspectCrop
                                clip: true
                            }
                            Rectangle {
                                visible: !win.rowLayout
                                anchors.centerIn: parent
                                width: Math.min(parent.width, port.implicitWidth + 18)
                                height: 28
                                color: Qt.alpha(theme.background, 0.92)
                                radius: theme.radius
                                Caption { id: port; anchors.centerIn: parent; width: parent.width - 8; horizontalAlignment: Text.AlignHCenter; text: monitor.modelData.name }
                            }
                        }
                        Column {
                            visible: win.rowLayout
                            anchors.top: frame.bottom
                            width: parent.width
                            Rectangle {
                                anchors.horizontalCenter: parent.horizontalCenter
                                width: 5; height: 11; color: monitor.hot ? theme.accent : win.line
                            }
                            Rectangle {
                                anchors.horizontalCenter: parent.horizontalCenter
                                width: Math.min(parent.width * 0.34, 64)
                                height: 3
                                radius: Math.min(theme.radius, 2)
                                color: monitor.hot ? theme.accent : win.line
                            }
                            Item { width: 1; height: 11 }
                            Caption {
                                width: parent.width; height: 22
                                horizontalAlignment: Text.AlignHCenter
                                font.pixelSize: 16
                                font.weight: Font.DemiBold
                                color: monitor.hot ? theme.accent : theme.foreground
                                text: monitor.modelData.model || monitor.modelData.name
                            }
                            Caption {
                                width: parent.width; height: 21
                                horizontalAlignment: Text.AlignHCenter
                                font.pixelSize: 12
                                color: win.dim
                                text: width < 133 ? monitor.modelData.name : qsTr("%1  ·  %2 × %3").arg(monitor.modelData.name).arg(monitor.modelData.pixelsWide).arg(monitor.modelData.pixelsHigh)
                            }
                        }
                        MouseArea {
                            id: hit
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            hoverEnabled: true
                            onPositionChanged: win.navigating = false
                            onClicked: { win.navigating = false; win.openDisplay(monitor.index) }
                        }
                    }
                }
            }

            GridView {
                id: gallery
                objectName: "gallery"
                anchors.fill: parent
                visible: win.picking
                model: win.picking ? backend.wallpapers : []
                clip: true
                readonly property int columns: Math.min(5, Math.max(2, Math.floor(width / 215)), Math.max(1, count))
                cellWidth: width / columns
                cellHeight: Math.min(cellWidth * 0.59 + 34, height / Math.max(1, Math.floor(height / (cellWidth * 0.50 + 30))))
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar { policy: gallery.contentHeight > gallery.height + 1 ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff }
                delegate: Item {
                    id: tile
                    required property var modelData
                    required property int index
                    objectName: "wall" + index
                    width: gallery.cellWidth
                    height: gallery.cellHeight
                    readonly property bool chosen: !!win.display && win.display.path === modelData.path
                    enabled: picture.status === Image.Ready
                    readonly property bool over: mouse.containsMouse || (win.navigating && GridView.isCurrentItem)
                    Rectangle {
                        id: outline
                        x: 5; y: 2
                        width: parent.width - 10
                        height: parent.height - 37
                        color: Qt.alpha(theme.foreground, 0.05)
                        border.width: 2
                        border.color: tile.over || tile.chosen ? theme.accent : "transparent"
                        radius: theme.radius
                        Image {
                            id: picture
                            anchors.fill: parent
                            anchors.margins: 4
                            source: tile.modelData.preview
                            sourceSize: Qt.size(600, 360)
                            fillMode: Image.PreserveAspectCrop
                            asynchronous: true
                            clip: true
                        }
                        Rectangle {
                            visible: tile.chosen
                            anchors { top: parent.top; right: parent.right; margins: 10 }
                            width: 24; height: 24; radius: 12
                            color: theme.accent
                            Caption { anchors.centerIn: parent; color: theme.accentForeground; text: "✓"; font.bold: true }
                        }
                    }
                    Caption {
                        anchors.top: outline.bottom
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: parent.width - 18
                        height: 26
                        horizontalAlignment: Text.AlignHCenter
                        color: tile.over || tile.chosen ? theme.accent : theme.foreground
                        text: picture.status === Image.Error ? qsTr("Preview unavailable") : (tile.modelData.video ? "▶  " : "") + tile.modelData.title
                    }
                    MouseArea {
                        id: mouse
                        anchors.fill: parent
                        hoverEnabled: true
                        onPositionChanged: win.navigating = false
                        cursorShape: tile.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                        onClicked: if (tile.enabled) { win.navigating = false; win.apply(tile.modelData.path) }
                    }
                }
            }
            Caption {
                anchors.centerIn: parent
                visible: win.picking && !gallery.count
                text: qsTr("This theme has no wallpapers.")
            }
        }
    }

    Popup {
        id: help
        objectName: "help"
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 24
        background: Rectangle { color: theme.background; border.color: theme.colors.selection; radius: theme.radius }
        ColumnLayout {
            spacing: 9
            LayoutMirroring.enabled: win.rtl
            LayoutMirroring.childrenInherit: true
            Repeater {
                model: [
                    {keys: "← ↑ ↓ →", action: qsTr("Move selection")},
                    {keys: "Space / Enter", action: qsTr("Choose")},
                    {keys: "R", action: qsTr("Follow Omarchy")},
                    {keys: "Ctrl+Z / Ctrl+Shift+Z", action: qsTr("Undo / redo")},
                    {keys: "Esc", action: qsTr("Back or close")},
                    {keys: "?", action: qsTr("Keyboard shortcuts")},
                    {keys: "Q", action: qsTr("Quit")}
                ]
                delegate: RowLayout {
                    required property var modelData
                    spacing: 24
                    Caption { Layout.preferredWidth: 170; text: modelData.keys; color: theme.accent; font.bold: true }
                    Caption { text: modelData.action }
                }
            }
        }
    }
}
