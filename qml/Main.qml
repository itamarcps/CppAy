import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: window
    visible: true
    flags: Qt.Window | Qt.FramelessWindowHint | Qt.WindowMinimizeButtonHint | Qt.WindowMaximizeButtonHint | Qt.WindowCloseButtonHint
    width: 1060; height: 680
    minimumWidth: 760; minimumHeight: 520
    title: player.title === "C++Ay" ? "C++Ay" : player.title + " — C++Ay"
    color: "#292e35"
    background: Rectangle {
        color: "#292e35"
        border.color: window.active ? "#697582" : "#444c56"
        border.width: window.visibility === Window.Maximized ? 0 : 1
    }
    WindowResizeHandles { targetWindow: window }
    font.family: Qt.platform.os === "windows" ? "Segoe UI" : "Noto Sans"
    font.pixelSize: 12
    palette.window: "#343a42"
    palette.base: "#191e24"
    palette.text: "#dfe3e8"
    palette.windowText: "#dfe3e8"
    palette.button: "#474f59"
    palette.buttonText: "#e9edf0"
    palette.highlight: "#886636"
    palette.highlightedText: "#fff0cd"
    property string monoFont: Qt.platform.os === "windows" ? "Consolas" : "DejaVu Sans Mono"
    function time(seconds) {
        let s = Math.max(0, Math.floor(seconds)), h = Math.floor(s/3600), m = Math.floor(s%3600/60)
        return (h ? h + ":" + m.toString().padStart(2,"0") : m.toString().padStart(2,"0")) + ":" + (s%60).toString().padStart(2,"0")
    }
    function showMixer() { mixer.open() }
    function hideMixer() { mixer.close() }
    component SkinMenu: Menu {
        implicitWidth: 240; popupType: Popup.Item
        padding: 3
        background: Rectangle { color: "#353c45"; border.color: "#89929e"; radius: 2 }
        delegate: MenuItem {
            id: menuEntry
            implicitWidth: 234; implicitHeight: 27
            contentItem: Label { text: menuEntry.text; font: menuEntry.font; color: menuEntry.enabled ? "#edf0f2" : "#858b95"; leftPadding: 23; rightPadding: 34; verticalAlignment: Text.AlignVCenter }
            background: Rectangle { color: menuEntry.highlighted ? "#775c35" : "transparent"; border.color: menuEntry.highlighted ? "#be9859" : "transparent"; radius: 1 }
            indicator: Label { x: 8; anchors.verticalCenter: parent.verticalCenter; text: "✓"; visible: menuEntry.checked; color: "#efc67c" }
        }
    }
    component ColumnTitle: Label {
        property string key
        property string title
        readonly property bool sorted: player.sortKey===key
        text: title+(sorted ? (player.sortDescending ? "  ▼" : "  ▲") : "")
        color: sorted ? "#fbe2b0" : sortArea.containsMouse ? "#ffffff" : "#ebedf0"; font.pixelSize: 11; elide: Text.ElideRight
        MouseArea { id: sortArea; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: player.sortBy(parent.key) }
        ToolTip.visible: sortArea.containsMouse; ToolTip.delay: 800; ToolTip.text: "Sort the playlist by "+title.toLowerCase()
    }
    component SkinDialog: Dialog {
        id: dialogControl
        padding: 12
        background: Rectangle { color: "#343b45"; border.color: "#9ca7b2"; radius: 3 }
        header: Rectangle {
            implicitHeight: 33
            gradient: Gradient { GradientStop { position: 0; color: "#687580" } GradientStop { position: 1; color: "#424d59" } }
            Label { anchors.fill: parent; anchors.leftMargin: 12; text: dialogControl.title; verticalAlignment: Text.AlignVCenter; color: "#f0ddb6"; font.bold: true; font.pixelSize: 12 }
        }
        footer: DialogButtonBox {
            standardButtons: dialogControl.standardButtons
            padding: 10; spacing: 6; alignment: Qt.AlignRight
            buttonLayout: DialogButtonBox.WinLayout
            delegate: RetroButton { implicitWidth: 80 }
            background: Rectangle { color: "#2c333c"; border.color: "#515e6b" }
            onAccepted: dialogControl.accept()
            onRejected: dialogControl.reject()
        }
        Overlay.modal: Rectangle { color: Qt.rgba(0,0,0,.55) }
    }
    header: WindowTitleBar {
        id: titleBar
        targetWindow: window
        MenuBar {
        objectName: "windowMenuBar"
        parent: titleBar.menuHost
        width: implicitWidth; height: parent.height
        background: null
        delegate: MenuBarItem {
            id: menuButton
            implicitHeight: 34; leftPadding: 10; rightPadding: 10
            contentItem: Label { text: menuButton.text; color: "#e7eaed"; font: menuButton.font; verticalAlignment: Text.AlignVCenter }
            background: Rectangle { color: menuButton.highlighted ? "#74603f" : "transparent"; border.color: menuButton.highlighted ? "#b2955c" : "transparent" }
        }
        SkinMenu {
            title: "File"
            Action { text: "Add files…"; shortcut: "L"; onTriggered: player.browse("files") }
            Action { text: "Add folder…"; shortcut: "Shift+L"; onTriggered: player.browse("folder") }
            Action { text: "Open playlist…"; onTriggered: player.browse("playlistOpen") }
            Action { text: "Save playlist…"; onTriggered: player.browse("playlistSave") }
            MenuSeparator {}
            Action { text: "Export song to WAV…"; enabled: player.duration>0 && !player.busy && !player.exporting; onTriggered: player.browse("wav") }
            Action { text: "Export playlist to WAV…"; enabled: player.playlistModel.count>0 && !player.exporting; onTriggered: player.browse("batch") }
            MenuSeparator {}
            Action { text: "Exit"; shortcut: "Ctrl+Q"; onTriggered: Qt.quit() }
        }
        SkinMenu {
            title: "Playback"
            Action { text: "Play"; shortcut: "X"; onTriggered: player.play() }
            Action { text: "Pause / resume"; shortcut: "C"; onTriggered: player.pause() }
            Action { text: "Stop"; shortcut: "V"; onTriggered: player.stop() }
            Action { text: "Previous track"; shortcut: "Z"; onTriggered: player.next(-1) }
            Action { text: "Next track"; shortcut: "B"; onTriggered: player.next(1) }
            MenuSeparator {}
            Action { text: "No repeat"; checkable: true; checked: player.repeat===0; onTriggered: player.repeat=0 }
            Action { text: "Repeat playlist"; checkable: true; checked: player.repeat===1; onTriggered: player.repeat=1 }
            Action { text: "Repeat song"; checkable: true; checked: player.repeat===2; onTriggered: player.repeat=2 }
            Action { text: "Shuffle"; checkable: true; checked: player.shuffle; shortcut: "S"; onTriggered: player.shuffle=!player.shuffle }
        }
        SkinMenu {
            title: "Tools"
            Action { text: "Mixer & emulation…"; shortcut: "G"; onTriggered: mixer.open() }
            Action { text: "Unmute all channels"; enabled: player.muted!==0; onTriggered: { for(let v=0;v<6;v++) if(player.muted & (1<<v)) player.toggleMute(v) } }
            MenuSeparator {}
            Action { text: "About C++Ay"; onTriggered: about.open() }
        }
        }
    }
    Settings { id: display; category: "Display"; property bool remaining: false }
    property real scrub: -1
    property int rowHeight: 22
    Shortcut { sequence: "Left"; enabled: !mixer.visible && !search.activeFocus; onActivated: player.seek(player.position-5) }
    Shortcut { sequence: "Right"; enabled: !mixer.visible && !search.activeFocus; onActivated: player.seek(player.position+5) }
    Shortcut { sequence: "Up"; enabled: !list.activeFocus && !search.activeFocus && !mixer.visible; onActivated: player.volume=Math.min(1,player.volume+.05) }
    Shortcut { sequence: "Down"; enabled: !list.activeFocus && !search.activeFocus && !mixer.visible; onActivated: player.volume=Math.max(0,player.volume-.05) }
    Shortcut { sequence: "R"; enabled: !mixer.visible; onActivated: player.repeat=(player.repeat+1)%3 }
    Shortcut { sequence: StandardKey.Find; onActivated: { search.forceActiveFocus(); search.selectAll() } }

    ColumnLayout {
        id: layoutRoot; objectName: "layoutRoot"
        anchors.fill: parent; anchors.margins: 7; spacing: 6
        Rectangle {
            Layout.fillWidth: true; Layout.preferredHeight: window.height<600 ? 38 : 50; Layout.minimumHeight: Layout.preferredHeight
            radius: 3; border.color: "#161b21"
            gradient: Gradient { GradientStop { position: 0; color: "#65707c" } GradientStop { position: .5; color: "#444c57" } GradientStop { position: 1; color: "#353d47" } }
            RowLayout {
                anchors.fill: parent; anchors.margins: 5; anchors.leftMargin: 8; spacing: 6
                Image {
                    objectName: "brandLogo"
                    source: "qrc:/assets/cppay-logo.png"
                    fillMode: Image.PreserveAspectFit; smooth: true; mipmap: true
                    Layout.preferredHeight: window.height<600 ? 28 : 40; Layout.preferredWidth: Layout.preferredHeight*5
                    Accessible.role: Accessible.Graphic; Accessible.name: "C++Ay · Chip Music System"
                }
                Item { Layout.fillWidth: true }
                RetroButton { text: "Mixer…"; onClicked: mixer.open(); ToolTip.visible: hovered; ToolTip.delay: 600; ToolTip.text: "Chip, clock, stereo and output settings (G)" }
            }
        }
        RowLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumHeight: 0; spacing: 6
            RetroPanel {
                id: deck; objectName: "playerDeck"
                Layout.preferredWidth: 302; Layout.minimumWidth: 302; Layout.maximumWidth: 302
                Layout.fillHeight: true; clip: true
                ColumnLayout {
                    anchors.fill: parent; anchors.margins: 8; spacing: 6
                    Rectangle {
                        objectName: "positionDisplay"
                        Layout.fillWidth: true; Layout.preferredHeight: 108; Layout.minimumHeight: 108
                        color: "#111a1d"; border.color: "#798187"; radius: 2
                        ColumnLayout {
                            anchors.fill: parent; anchors.margins: 9; spacing: 3
                            RowLayout {
                                Layout.fillWidth: true
                                Label {
                                    objectName: "playbackState"
                                    text: player.busy ? "LOADING" : player.playing ? "PLAYING" : player.duration<=0 ? "READY"
                                        : player.position>=player.duration-.05 ? "FINISHED" : player.position>0 ? "PAUSED" : "STOPPED"
                                    color: player.playing ? "#edc471" : "#b8a77b"; font.pixelSize: 10; font.letterSpacing: 1
                                }
                                Item { Layout.fillWidth: true }
                                Rectangle { width: 5; height: 5; radius: 1; color: player.playing ? "#edc471" : "#4b524b" }
                                Label { text: player.ym ? "YM2149F" : "AY-3-8910"; color: "#899990"; font.pixelSize: 10 }
                            }
                            Label { text: player.title; Layout.fillWidth: true; elide: Text.ElideRight; color: "#efcb82"; font.bold: true; font.pixelSize: 14; ToolTip.visible: titleHover.hovered; ToolTip.text: text; HoverHandler { id: titleHover } }
                            Label { text: player.author || "Unknown author"; Layout.fillWidth: true; elide: Text.ElideRight; color: player.author ? "#9faeaa" : "#66736f"; font.italic: !player.author; font.pixelSize: 11 }
                            RowLayout {
                                Layout.fillWidth: true
                                Label {
                                    objectName: "elapsedTime"
                                    readonly property real shown: window.scrub>=0 ? window.scrub : player.position
                                    text: display.remaining && player.duration>0 ? "-"+time(player.duration-shown) : time(shown)
                                    font.family: window.monoFont; font.pixelSize: 28; color: "#f4ce81"
                                    MouseArea { id: timeToggle; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: display.remaining=!display.remaining }
                                    ToolTip.visible: timeToggle.containsMouse; ToolTip.delay: 600; ToolTip.text: display.remaining ? "Show elapsed time" : "Show remaining time"
                                }
                                Label { text: "/ "+time(player.duration); color: "#8f9a91"; font.family: window.monoFont; font.pixelSize: 12 }
                                Item { Layout.fillWidth: true }
                                Column {
                                    Label { text: (player.rate/1000).toFixed(1)+" kHz"; color: "#a8b4ac"; font.pixelSize: 10; anchors.right: parent.right }
                                    Label { text: [player.format, player.filtered ? "FIR" : "AVG"].filter(t => t).join(" · "); color: "#788980"; font.pixelSize: 10; anchors.right: parent.right }
                                }
                            }
                        }
                    }
                    GridLayout {
                        id: scopeGrid; objectName: "scopeGrid"
                        Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumHeight: 0
                        columns: player.voiceCount>3 ? 2 : 1; rowSpacing: 4; columnSpacing: 4
                        Repeater {
                            model: player.voiceCount
                            delegate: Rectangle {
                                id: scopeCell
                                required property int index
                                readonly property bool muted: (player.muted>>index) & 1
                                Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumHeight: 0
                                color: "#10191d"; border.color: scopeArea.containsMouse ? "#8a949e" : "#56606a"; radius: 1; clip: true
                                Layout.row: index%3; Layout.column: Math.floor(index/3)
                                property color traceColor: muted ? "#46524f" : ["#b8cd86","#86bcc8","#e1b46d"][index%3]
                                onMutedChanged: voiceScope.requestPaint()
                                Label { x: 6; y: 2; text: (player.voiceCount>3 ? "AY "+(Math.floor(index/3)+1)+" / " : "CHANNEL ")+["A","B","C"][index%3]+(scopeCell.muted ? " · MUTED" : ""); font.pixelSize: 10; color: scopeCell.muted ? "#c97a62" : scopeCell.traceColor; font.letterSpacing: 1 }
                                Canvas {
                                    id: voiceScope; objectName: "channelScope"+scopeCell.index; clip: true
                                    anchors.fill: parent; anchors.margins: 5; anchors.topMargin: 17
                                    onPaint: {
                                        let c=getContext("2d");c.reset();c.save();c.beginPath();c.rect(0,0,width,height);c.clip();c.lineWidth=1;c.strokeStyle="#233035"
                                        for(let x=0;x<width;x+=20){c.beginPath();c.moveTo(x,0);c.lineTo(x,height);c.stroke()}
                                        for(let y=height/2%12;y<height;y+=12){c.beginPath();c.moveTo(0,y);c.lineTo(width,y);c.stroke()}
                                        let channels=player.channelScopes, v=channels.length>scopeCell.index ? channels[scopeCell.index] : []
                                        c.strokeStyle=scopeCell.traceColor;c.lineWidth=1.2;c.beginPath()
                                        if(v.length<2){c.moveTo(0,height/2);c.lineTo(width,height/2)}
                                        else {
                                            let low=v[0],high=v[0];for(let a of v){low=Math.min(low,a);high=Math.max(high,a)}
                                            let center=(low+high)/2,scale=.43/Math.max(.5,(high-low)/2)
                                            for(let i=0;i<v.length;i++){
                                                let x=i*width/(v.length-1),y=Math.max(2,Math.min(height-2,height/2-(v[i]-center)*height*scale))
                                                if(i===0)c.moveTo(x,y);else c.lineTo(x,y)
                                            }
                                        }
                                        c.stroke();c.restore()
                                    }
                                    onWidthChanged: requestPaint()
                                    onHeightChanged: requestPaint()
                                    Connections { target: player; function onVisualChanged(){voiceScope.requestPaint()} }
                                }
                                MouseArea {
                                    id: scopeArea; objectName: "scopeMute"+scopeCell.index
                                    anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; acceptedButtons: Qt.LeftButton | Qt.RightButton
                                    onClicked: mouse => { if(mouse.button===Qt.RightButton) player.solo(scopeCell.index); else player.toggleMute(scopeCell.index) }
                                }
                                ToolTip.visible: scopeArea.containsMouse; ToolTip.delay: 800
                                ToolTip.text: (scopeCell.muted ? "Click to unmute" : "Click to mute")+" · right-click to solo\nAffects playback only, never WAV export"
                            }
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true; Layout.preferredHeight: 14; Layout.minimumHeight: 14; spacing: 5
                        Repeater {
                            model: 2
                            delegate: RowLayout {
                                required property int index
                                Layout.fillWidth: true; spacing: 4
                                Label { text: index===0 ? "L" : "R"; color: "#a8b1ba"; font.pixelSize: 10 }
                                Rectangle {
                                    Layout.fillWidth: true; height: 9; color: "#151c22"; border.color: "#677079"
                                    Rectangle { x: 1; y: 1; height: parent.height-2; width: Math.min(1,index===0 ? player.peakLeft : player.peakRight)*(parent.width-2); gradient: Gradient { orientation: Gradient.Horizontal; GradientStop { position: 0; color: "#718c60" } GradientStop { position: .75; color: "#bea66c" } GradientStop { position: 1; color: "#cb7058" } } }
                                    Repeater { model: 14; Rectangle { required property int index; x: (index+1)*parent.width/15; width: 1; height: parent.height; color: "#252d32" } }
                                }
                            }
                        }
                    }
                    Rectangle {
                        id: timeline; objectName: "timeline"
                        Layout.fillWidth: true; Layout.preferredHeight: 40; Layout.minimumHeight: 40
                        color: "#141c22"; border.color: seekArea.containsMouse ? "#8a949e" : "#68717c"; clip: true
                        readonly property real cursor: player.duration>0 ? (window.scrub>=0 ? window.scrub : player.position)/player.duration : 0
                        Accessible.role: Accessible.Slider; Accessible.name: "Playback position"
                        Canvas {
                            id: waveform; anchors.fill: parent; anchors.margins: 3
                            onPaint: {
                                let c=getContext("2d");c.reset();let v=player.waveform
                                c.strokeStyle="#334047";c.beginPath();c.moveTo(0,height/2);c.lineTo(width,height/2);c.stroke()
                                for(let i=0;i<v.length;i++){let x=i*width/v.length,h=Math.max(1,v[i]*height*.9);c.fillStyle=i/v.length<timeline.cursor?"#c7a267":"#586963";c.fillRect(x,(height-h)/2,Math.max(1,width/v.length-1),h)}
                            }
                            onWidthChanged: requestPaint()
                            Connections { target: player; function onVisualChanged(){waveform.requestPaint()} function onPositionChanged(){waveform.requestPaint()} }
                            Connections { target: window; function onScrubChanged(){waveform.requestPaint()} }
                        }
                        Rectangle { width: 1; y: 1; height: parent.height-2; color: "#f1d49d"; x: 1+timeline.cursor*(parent.width-3) }
                        Rectangle {
                            visible: seekArea.containsMouse && player.duration>0 && window.scrub<0
                            x: Math.max(1, Math.min(parent.width-width-1, seekArea.mouseX-width/2)); y: 1
                            width: hoverTime.implicitWidth+8; height: hoverTime.implicitHeight+2; radius: 1; color: "#d9283035"; border.color: "#68717c"
                            Label { id: hoverTime; anchors.centerIn: parent; text: time(seekArea.mouseX/seekArea.width*player.duration); color: "#e8dcc0"; font.family: window.monoFont; font.pixelSize: 10 }
                        }
                        MouseArea {
                            id: seekArea; objectName: "seekWaveform"; anchors.fill: parent; enabled: player.duration>0; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                            function at(x) { return Math.max(0, Math.min(1, x/width))*player.duration }
                            onPressed: mouse => window.scrub=at(mouse.x)
                            onPositionChanged: mouse => { if(pressed) window.scrub=at(mouse.x) }
                            onReleased: mouse => { player.seek(at(mouse.x)); window.scrub=-1 }
                            onCanceled: window.scrub=-1
                        }
                    }
                    RowLayout {
                        objectName: "volumeControls"
                        Layout.fillWidth: true; Layout.preferredHeight: 24; Layout.minimumHeight: 24; spacing: 5
                        Label { text: "VOL"; color: "#b2bac2"; font.pixelSize: 10 }
                        RetroSlider { Layout.fillWidth: true; implicitWidth: 60; from: 0; to: 1; value: player.volume; onMoved: player.volume=value; Accessible.name: "Volume" }
                        Label { text: Math.round(player.volume*100)+"%"; Layout.preferredWidth: 30; color: "#d6c299"; font.family: window.monoFont; font.pixelSize: 10 }
                        RetroButton { implicitWidth: 58; implicitHeight: 24; text: "SHUFFLE"; font.pixelSize: 10; checkable: true; checked: player.shuffle; onToggled: player.shuffle=checked; Accessible.name: "Shuffle"; ToolTip.visible: hovered; ToolTip.delay: 600; ToolTip.text: "Play the playlist in random order (S)" }
                        RetroButton {
                            objectName: "repeatButton"
                            implicitWidth: 58; implicitHeight: 24; font.pixelSize: 10
                            text: ["REPEAT","RPT ALL","RPT ONE"][player.repeat]; checked: player.repeat>0
                            onClicked: player.repeat=(player.repeat+1)%3
                            Accessible.name: ["Repeat off","Repeat playlist","Repeat song"][player.repeat]
                            ToolTip.visible: hovered; ToolTip.delay: 600; ToolTip.text: ["No repeat","Repeat the whole playlist","Repeat the current song"][player.repeat]+" · click or R to change"
                        }
                    }
                    RowLayout {
                        objectName: "transportControls"
                        Layout.fillWidth: true; Layout.preferredHeight: 37; Layout.minimumHeight: 37; spacing: 4
                        RetroButton { Layout.fillWidth: true; implicitWidth: 42; implicitHeight: 36; symbol: "previous"; text: "Previous (Z)"; Accessible.name: "Previous track"; onClicked: player.next(-1) }
                        RetroButton { Layout.fillWidth: true; implicitWidth: 68; implicitHeight: 36; accent: true; symbol: player.playing && player.selected===player.currentTrack ? "pause" : "play"; text: player.playing && player.selected===player.currentTrack ? "Pause (C)" : "Play (X)"; Accessible.name: player.playing && player.selected===player.currentTrack ? "Pause" : "Play"; enabled: player.playlistModel.count>0 && !player.busy; onClicked: {if(player.selected!==player.currentTrack)player.play();else player.pause()} }
                        RetroButton { Layout.fillWidth: true; implicitWidth: 42; implicitHeight: 36; symbol: "stop"; text: "Stop (V)"; Accessible.name: "Stop"; onClicked: player.stop() }
                        RetroButton { Layout.fillWidth: true; implicitWidth: 42; implicitHeight: 36; symbol: "next"; text: "Next (B)"; Accessible.name: "Next track"; onClicked: player.next(1) }
                    }
                }
            }
            RetroPanel {
                id: playlistPanel; objectName: "playlistPanel"
                Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumWidth: 420; clip: true
                readonly property bool showAuthor: width>=430
                readonly property bool showType: width>=600
                readonly property int authorWidth: Math.min(180, Math.max(110, width*.26))
                readonly property int digits: Math.max(2, String(player.playlistModel.count).length)
                ColumnLayout {
                    anchors.fill: parent; anchors.margins: 6; spacing: 4
                    RowLayout {
                        Layout.fillWidth: true; Layout.preferredHeight: 26; Layout.minimumHeight: 26; spacing: 8
                        Label { text: "PLAYLIST"; color: "#dce2e9"; font.bold: true; font.pixelSize: 11; font.letterSpacing: 1 }
                        TextField {
                            id: search; objectName: "playlistSearch"
                            Layout.fillWidth: true; Layout.maximumWidth: 300; implicitHeight: 24
                            leftPadding: 22; rightPadding: clearSearch.visible ? 22 : 7; topPadding: 0; bottomPadding: 0
                            font.pixelSize: 11; color: "#e3e7eb"; selectionColor: "#886836"; selectedTextColor: "#fff0cd"
                            placeholderText: "Filter title, author, type (Ctrl+F)"; placeholderTextColor: "#6f7b86"
                            text: player.filter; onTextEdited: player.filter=text
                            background: Rectangle {
                                radius: 2; color: "#1b2127"; border.color: search.activeFocus ? "#e8b65d" : player.filter ? "#bc9457" : "#5f6872"
                                Label { x: 7; anchors.verticalCenter: parent.verticalCenter; text: "⌕"; color: search.activeFocus ? "#edbf6c" : "#8d97a1"; font.pixelSize: 13 }
                            }
                            Label {
                                id: clearSearch; visible: search.text.length>0
                                anchors.right: parent.right; anchors.rightMargin: 7; anchors.verticalCenter: parent.verticalCenter
                                text: "✕"; color: clearArea.containsMouse ? "#f0c275" : "#8d97a1"; font.pixelSize: 11
                                MouseArea { id: clearArea; anchors.fill: parent; anchors.margins: -4; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: { player.filter=""; search.forceActiveFocus() } }
                            }
                            Keys.onEscapePressed: { player.filter=""; list.forceActiveFocus() }
                            Keys.onDownPressed: list.forceActiveFocus()
                            function play() { list.forceActiveFocus(); if(list.count>0) player.activate(player.sourceRow(Math.max(0,list.currentIndex))) }
                            Keys.onReturnPressed: play()
                            Keys.onEnterPressed: play()
                        }
                        Item { Layout.fillWidth: true }
                        Label {
                            objectName: "playlistSummary"
                            Layout.maximumWidth: playlistPanel.width*.4; elide: Text.ElideLeft; horizontalAlignment: Text.AlignRight
                            text: (player.filter ? player.visibleTracks.count+" / " : "")+player.playlistModel.count+" TRACKS"
                                + (player.playlistModel.totalSeconds>0 ? " · "+time(player.playlistModel.totalSeconds)+(player.playlistModel.untimed>0 ? "+" : "") : "")
                            color: "#b6a481"; font.pixelSize: 10; font.family: window.monoFont
                        }
                    }
                    Rectangle {
                        Layout.fillWidth: true; Layout.preferredHeight: 23; Layout.minimumHeight: 23
                        border.color: "#1a1e24"
                        gradient: Gradient { GradientStop { position: 0; color: "#76808b" } GradientStop { position: 1; color: "#48535e" } }
                        RowLayout {
                            anchors.fill: parent; anchors.leftMargin: 5; anchors.rightMargin: 14; spacing: 8
                            Label { text: "#"; Layout.preferredWidth: playlistPanel.digits*7+8; color: "#ebedf0"; font.pixelSize: 11 }
                            ColumnTitle { key: "title"; title: "Title"; Layout.fillWidth: true }
                            ColumnTitle { key: "author"; title: "Author"; visible: playlistPanel.showAuthor; Layout.preferredWidth: playlistPanel.authorWidth }
                            ColumnTitle { key: "format"; title: "Type"; visible: playlistPanel.showType; Layout.preferredWidth: 44 }
                            ColumnTitle { key: "time"; title: "Time"; Layout.preferredWidth: 52; horizontalAlignment: Text.AlignRight }
                        }
                    }
                    Rectangle {
                        Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumHeight: 0
                        color: "#181d23"; border.color: list.activeFocus ? "#8c7a58" : "#68727d"
                        ListView {
                            id: list; objectName: "playlistView"
                            anchors.fill: parent; anchors.margins: 1; clip: true
                            model: player.visibleTracks; spacing: 0; activeFocusOnTab: true
                            boundsBehavior: Flickable.StopAtBounds; keyNavigationEnabled: false
                            property bool dragging: false
                            property int gap: -1
                            property real pointerY: 0
                            ScrollBar.vertical: ScrollBar { id: listScroll; width: 12; policy: ScrollBar.AsNeeded }
                            // Follow the selection only when it moves; other updates keep the scroll position.
                            function sync() { let row=player.viewRow(player.selected); if(row===currentIndex) return; currentIndex=row; if(row>=0) positionViewAtIndex(row, ListView.Contain) }
                            function step(delta, modifiers) {
                                if(count===0) return
                                let row=Math.max(0, Math.min(count-1, (currentIndex<0 ? 0 : currentIndex)+delta))
                                player.select(player.sourceRow(row), modifiers & Qt.ShiftModifier ? 2 : 0)
                            }
                            Keys.onPressed: event => {
                                let page=Math.max(1, Math.floor(height/window.rowHeight)-1), ctrl=event.modifiers & Qt.ControlModifier
                                if((event.key===Qt.Key_Up || event.key===Qt.Key_Down) && ctrl) player.shiftSelected(event.key===Qt.Key_Up ? -1 : 1)
                                else if(event.key===Qt.Key_Up) step(-1, event.modifiers)
                                else if(event.key===Qt.Key_Down) step(1, event.modifiers)
                                else if(event.key===Qt.Key_PageUp) step(-page, event.modifiers)
                                else if(event.key===Qt.Key_PageDown) step(page, event.modifiers)
                                else if(event.key===Qt.Key_Home) step(-count, event.modifiers)
                                else if(event.key===Qt.Key_End) step(count, event.modifiers)
                                else if(event.matches(StandardKey.SelectAll)) player.selectAll()
                                else if(event.key===Qt.Key_Delete) player.removeSelected()
                                else if(event.key===Qt.Key_Return || event.key===Qt.Key_Enter) { if(currentIndex>=0) player.activate(player.sourceRow(currentIndex)) }
                                else return
                                event.accepted=true
                            }
                            delegate: Rectangle {
                                id: trackRow
                                required property int index
                                required property int playlistRow
                                required property string filePath
                                required property string trackTitle
                                required property string trackAuthor
                                required property string trackFormat
                                required property real trackDuration
                                required property string metadataError
                                required property bool trackMarked
                                readonly property bool playingRow: playlistRow===player.currentTrack
                                width: ListView.view.width; height: window.rowHeight
                                color: trackMarked ? "#6d5736" : rowHover.hovered && !list.dragging ? "#333f49" : index%2===0 ? "#181d23" : "#20262d"
                                border.color: trackMarked ? "#ad8c54" : playlistRow===player.selected && list.activeFocus ? "#7d6a49" : "transparent"
                                HoverHandler { id: rowHover }
                                RowLayout {
                                    anchors.fill: parent; spacing: 8
                                    Label { text: trackRow.playingRow ? "▶" : (trackRow.playlistRow+1).toString().padStart(playlistPanel.digits,"0"); Layout.leftMargin: 5; Layout.preferredWidth: playlistPanel.digits*7+8; color: trackRow.playingRow ? "#f0c275" : "#717f8d"; font.family: window.monoFont; font.pixelSize: 10 }
                                    Label { text: trackRow.trackTitle; Layout.fillWidth: true; elide: Text.ElideRight; color: trackRow.playingRow ? "#f3d69b" : trackRow.metadataError ? "#c99a86" : "#d4dde5"; font.pixelSize: 11 }
                                    Label { text: trackRow.trackAuthor; visible: playlistPanel.showAuthor; Layout.preferredWidth: playlistPanel.authorWidth; elide: Text.ElideRight; color: "#8f9ca9"; font.pixelSize: 11 }
                                    Label { text: trackRow.trackFormat; visible: playlistPanel.showType; Layout.preferredWidth: 44; elide: Text.ElideRight; color: "#8eacbd"; font.pixelSize: 10 }
                                    Label { text: trackRow.trackDuration>=0 ? time(trackRow.trackDuration) : "—"; Layout.preferredWidth: 52; Layout.rightMargin: 14; horizontalAlignment: Text.AlignRight; color: "#aab8bf"; font.pixelSize: 10; font.family: window.monoFont }
                                }
                                ToolTip.visible: rowHover.hovered && !list.dragging; ToolTip.delay: 700
                                ToolTip.text: trackTitle+(trackAuthor ? "\n"+trackAuthor : "")+"\n"+filePath+(metadataError ? "\n"+metadataError : "")
                            }
                            // One handler for the whole list, so a drag survives rows scrolling out.
                            MouseArea {
                                id: rows; objectName: "playlistPointer"
                                parent: list; anchors.fill: parent; anchors.rightMargin: listScroll.visible ? listScroll.width : 0
                                acceptedButtons: Qt.LeftButton | Qt.RightButton; preventStealing: true
                                property int pressedRow: -1
                                property real pressY: 0
                                property bool deferred: false
                                function rowAt(y) { return list.indexAt(10, y+list.contentY) }
                                function gapAt(y) { return Math.max(0, Math.min(list.count, Math.round((y+list.contentY)/window.rowHeight))) }
                                onPressed: mouse => {
                                    list.forceActiveFocus()
                                    pressedRow=rowAt(mouse.y); pressY=mouse.y; deferred=false
                                    if(pressedRow<0) return
                                    let row=player.sourceRow(pressedRow), marked=player.isMarked(row)
                                    if(mouse.button===Qt.RightButton) {
                                        if(!marked) player.select(row)
                                        playlistTools.popup()
                                    } else if(mouse.modifiers & Qt.ShiftModifier) player.select(row, 2)
                                    else if(mouse.modifiers & Qt.ControlModifier) player.select(row, 1)
                                    else if(marked) deferred=true
                                    else player.select(row)
                                }
                                onPositionChanged: mouse => {
                                    list.pointerY=mouse.y
                                    if(!pressed || pressedRow<0 || !(pressedButtons & Qt.LeftButton) || player.filter || player.busy) return
                                    if(!list.dragging && Math.abs(mouse.y-pressY)>5) list.dragging=true
                                    if(list.dragging) list.gap=gapAt(mouse.y)
                                }
                                onReleased: mouse => {
                                    if(list.dragging) player.moveSelected(list.gap)
                                    else if(deferred) player.select(player.sourceRow(pressedRow))
                                    list.dragging=false; list.gap=-1; pressedRow=-1
                                }
                                onCanceled: { list.dragging=false; list.gap=-1; pressedRow=-1 }
                                onDoubleClicked: mouse => { let row=rowAt(mouse.y); if(row>=0 && mouse.button===Qt.LeftButton) player.activate(player.sourceRow(row)) }
                            }
                            Rectangle {
                                parent: list; visible: list.dragging; x: 2; width: list.width-4-(listScroll.visible ? listScroll.width : 0); height: 2
                                y: Math.max(0, Math.min(list.height-2, list.gap*window.rowHeight-list.contentY-1)); color: "#f0c275"
                            }
                            Timer {
                                interval: 30; repeat: true; running: list.dragging && (list.pointerY<24 || list.pointerY>list.height-24)
                                onTriggered: {
                                    let delta=list.pointerY<24 ? -12 : 12
                                    list.contentY=Math.max(0, Math.min(Math.max(0, list.contentHeight-list.height), list.contentY+delta))
                                    list.gap=rows.gapAt(list.pointerY)
                                }
                            }
                            Label { parent: list; anchors.centerIn: parent; visible: list.count===0; horizontalAlignment: Text.AlignHCenter; color: "#788795"; font.pixelSize: 12
                                text: player.playlistModel.count>0 ? "No tracks match “"+player.filter+"”" : "Your music library\n\nAdd files or a folder to begin.\nDouble-click or Enter plays · Delete removes\nDrag rows to reorder · Ctrl/Shift+click selects several" }
                            Connections { target: player; function onChanged(){list.sync()} }
                            Connections { target: player.visibleTracks; function onCountChanged(){list.sync()} }
                        }
                    }
                    RowLayout {
                        objectName: "playlistToolsBar"
                        Layout.fillWidth: true; Layout.preferredHeight: 28; Layout.minimumHeight: 28; spacing: 4
                        RetroButton { objectName: "addFilesButton"; text: "Add…"; onClicked: player.browse("files"); ToolTip.visible: hovered; ToolTip.delay: 600; ToolTip.text: "Add music files or playlists (L)" }
                        RetroButton { objectName: "addFolderButton"; text: "Folder…"; onClicked: player.browse("folder"); ToolTip.visible: hovered; ToolTip.delay: 600; ToolTip.text: "Add a folder and its subfolders (Shift+L)" }
                        RetroButton { objectName: "removeButton"; text: player.playlistModel.markedCount>1 ? "Remove ("+player.playlistModel.markedCount+")" : "Remove"; enabled: player.selected>=0 && !player.busy; onClicked: player.removeSelected() }
                        Item { Layout.fillWidth: true }
                        RetroButton { id: listToolsButton; objectName: "listToolsButton"; text: "List ▾"; onClicked: playlistTools.popup(listToolsButton, listToolsButton.width-playlistTools.width, -playlistTools.height-4) }
                    }
                }
                SkinMenu {
                    id: playlistTools; objectName: "playlistToolsMenu"
                    Action { text: "Play"; enabled: player.selected>=0 && !player.busy; onTriggered: player.activate(player.selected) }
                    MenuSeparator {}
                    Action { text: "Move up"; enabled: player.selected>0 && !player.busy; onTriggered: player.shiftSelected(-1) }
                    Action { text: "Move down"; enabled: player.selected>=0 && player.selected<player.playlistModel.count-1 && !player.busy; onTriggered: player.shiftSelected(1) }
                    Action { text: player.playlistModel.markedCount>1 ? "Remove "+player.playlistModel.markedCount+" tracks" : "Remove"; enabled: player.selected>=0 && !player.busy; onTriggered: player.removeSelected() }
                    Action { text: "Select all"; enabled: player.visibleTracks.count>0; onTriggered: player.selectAll() }
                    MenuSeparator {}
                    Action { text: "Sort by title"; enabled: !player.busy; onTriggered: player.sortBy("title") }
                    Action { text: "Sort by author"; enabled: !player.busy; onTriggered: player.sortBy("author") }
                    Action { text: "Sort by duration"; enabled: !player.busy; onTriggered: player.sortBy("time") }
                    MenuSeparator {}
                    Action { text: "Open playlist…"; onTriggered: player.browse("playlistOpen") }
                    Action { text: "Save playlist…"; onTriggered: player.browse("playlistSave") }
                    Action { text: "Clear playlist"; enabled: !player.busy; onTriggered: player.clearPlaylist() }
                    MenuSeparator {}
                    Action { text: "Export playlist to WAV…"; enabled: player.playlistModel.count>0 && !player.exporting; onTriggered: player.browse("batch") }
                }
            }
        }
        Rectangle {
            objectName: "statusStrip"
            Layout.fillWidth: true; Layout.preferredHeight: 25; Layout.minimumHeight: 25
            color: player.error.length>0 ? "#503730" : "#242b33"; border.color: player.error.length>0 ? "#a37760" : "#68727c"; radius: 1
            RowLayout {
                anchors.fill: parent; anchors.leftMargin: 7; anchors.rightMargin: 5; spacing: 7
                Label { text: player.error || (player.importing ? "Reading track information…" : player.status); Layout.fillWidth: true; elide: Text.ElideMiddle; color: player.error ? "#f0c6ae" : "#bec7d0"; font.pixelSize: 11; ToolTip.visible: statusHover.hovered; ToolTip.text: text; HoverHandler { id: statusHover } }
                Label { text: player.device || "OUTPUT: STANDBY"; visible: !player.busy && !player.exporting && window.width>950; Layout.maximumWidth: 300; elide: Text.ElideRight; color: "#8999a7"; font.pixelSize: 10 }
                ProgressBar { visible: player.busy || player.exporting; value: player.progress; Layout.preferredWidth: 100; Layout.preferredHeight: 9 }
                RetroButton { text: "Cancel"; visible: player.busy || player.exporting; implicitHeight: 20; onClicked: player.cancel() }
            }
        }
    }
    SkinDialog {
        id: mixer; objectName: "mixerDialog"; title: "Mixer & emulation"; modal: true; anchors.centerIn: parent
        function pan(mode) {
            let gains = [255,255,255,255,255,255]
            if (mode !== "Mono") {
                let echo = chip.currentIndex === 0 ? 85 : 13
                let slots = [[255,echo],[170,170],[echo,255]]
                for (let i=0;i<3;i++) { let channel=mode.charCodeAt(i)-65; gains[channel*2]=slots[i][0];gains[channel*2+1]=slots[i][1] }
            }
            al.value=gains[0];ar.value=gains[1];bl.value=gains[2];br.value=gains[3];cl.value=gains[4];cr.value=gains[5]
        }
        width: Math.min(window.width-40, 590); height: Math.min(window.height-70, 450); standardButtons: Dialog.Ok | Dialog.Cancel
        onOpened: { chip.currentIndex=player.ym?1:0; sampleRate.currentIndex=sampleRate.find(player.rate.toString()); filtering.checked=player.filtered; clock.value=player.clock; interrupts.value=Math.round(player.interruptHz*1000); preamp.value=player.preamp; let g=player.gains; al.value=g[0];ar.value=g[1];bl.value=g[2];br.value=g[3];cl.value=g[4];cr.value=g[5]; fileTiming.checked=player.fileTiming; stereo.currentIndex=0 }
        onAccepted: player.applySettings(chip.currentIndex===1, clock.value, interrupts.value/1000, parseInt(sampleRate.currentText), preamp.value, filtering.checked, [al.value,ar.value,bl.value,br.value,cl.value,cr.value],fileTiming.checked)
        component MixerGroup: GroupBox {
            padding: 9; topPadding: 16
            label: Label { x: 9; y: -1; text: parent.title; color: "#e4c589"; font.pixelSize: 11; font.bold: true }
            background: Rectangle { y: 6; height: parent.height-6; color: "#30363e"; border.color: "#626b75"; radius: 2 }
        }
        component GainSlider: RetroSlider {
            required property var coefficient
            objectName: coefficient.objectName + "Slider"
            Layout.fillWidth: true; implicitHeight: 22; from: 0; to: 255; stepSize: 1
            value: coefficient.value
            onMoved: coefficient.value = Math.round(value)
        }
        component GainValue: RetroSpinBox { from: 0; to: 255; editable: true; implicitWidth: 68; implicitHeight: 23 }
        contentItem: GridLayout {
            columns: 2; columnSpacing: 10; rowSpacing: 8
            MixerGroup {
                objectName: "mixerChannels"; title: "Channel amplification"; Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumHeight: implicitHeight; Layout.preferredWidth: 330
                ColumnLayout {
                    anchors.fill: parent; spacing: 3
                    GridLayout {
                        columns: 3; columnSpacing: 7; rowSpacing: 1; Layout.fillWidth: true
                        Label { text: "A · left"; font.pixelSize: 11 } GainSlider { coefficient: al } GainValue { id: al }
                        Label { text: "A · right"; font.pixelSize: 11 } GainSlider { coefficient: ar } GainValue { id: ar; objectName: "gainAR" }
                        Label { text: "B · left"; font.pixelSize: 11 } GainSlider { coefficient: bl } GainValue { id: bl }
                        Label { text: "B · right"; font.pixelSize: 11 } GainSlider { coefficient: br } GainValue { id: br }
                        Label { text: "C · left"; font.pixelSize: 11 } GainSlider { coefficient: cl } GainValue { id: cl }
                        Label { text: "C · right"; font.pixelSize: 11 } GainSlider { coefficient: cr } GainValue { id: cr }
                        Rectangle { Layout.columnSpan: 3; Layout.fillWidth: true; implicitHeight: 1; color: "#626b75"; Layout.topMargin: 4; Layout.bottomMargin: 4 }
                        Label { text: "Preamp"; font.pixelSize: 11 } GainSlider { coefficient: preamp } GainValue { id: preamp }
                    }
                    RowLayout {
                        Label { text: "Stereo"; font.pixelSize: 11 }
                        RetroComboBox { id: stereo; objectName: "mixerStereo"; Layout.fillWidth: true; implicitHeight: 26; model: ["Custom","Mono","ABC","ACB","BAC","BCA","CAB","CBA"]; onActivated: index => { if(index>0)mixer.pan(currentText) } }
                    }
                }
            }
            ColumnLayout {
                Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 205; spacing: 8
                MixerGroup {
                    title: "Sound chip"; Layout.fillWidth: true
                    RetroComboBox { id: chip; width: parent.width; implicitHeight: 26; model: ["AY-3-8910","YM2149F"] }
                }
                MixerGroup {
                    title: "Master clock · Hz"; Layout.fillWidth: true
                    ColumnLayout {
                        anchors.fill: parent; spacing: 4
                        RetroSpinBox { id: clock; Layout.fillWidth: true; from: 1000000; to: 3546800; value: 1773400; editable: true; implicitHeight: 26 }
                        RetroComboBox {
                            Layout.fillWidth: true; implicitHeight: 26; model: ["Clock presets…","ZX Spectrum · 1773400","Pentagon · 1750000","Atari ST · 2000000","Amstrad · 1000000"]
                            onActivated: index => { if(index>0)clock.value=[1773400,1750000,2000000,1000000][index-1] }
                        }
                    }
                }
                MixerGroup {
                    title: "Interrupt · Hz"; Layout.fillWidth: true
                    RetroSpinBox {
                        id: interrupts; width: parent.width; implicitHeight: 26; from: 1000; to: 2000000; value: 50000; stepSize: 1000; editable: true
                        textFromValue: function(value, locale) { return (value/1000).toFixed(3) }
                        valueFromText: function(text, locale) { return Math.round(parseFloat(text)*1000) }
                        validator: DoubleValidator { bottom: 1; top: 2000; decimals: 3; notation: DoubleValidator.StandardNotation }
                    }
                }
                Item { Layout.fillHeight: true }
            }
            MixerGroup {
                objectName: "mixerOutput"; title: "Output & resampling"; Layout.columnSpan: 2; Layout.fillWidth: true
                GridLayout {
                    anchors.fill: parent; columns: 3; columnSpacing: 9; rowSpacing: 3
                    Label { text: "PCM · Hz"; font.pixelSize: 11 }
                    RetroComboBox { id: sampleRate; implicitWidth: 100; implicitHeight: 26; model: ["22050","44100","48000","96000"] }
                    RetroCheckBox { id: filtering; text: "FIR filter"; checked: true }
                    RetroCheckBox { id: fileTiming; Layout.columnSpan: 3; text: "Use interrupt rate stored in register logs"; checked: true }
                }
            }
        }
    }

    SkinDialog {
        id: about; title: "About C++Ay"; anchors.centerIn: parent; modal: true; standardButtons: Dialog.Close; width: 480
        Label { width: parent.width; wrapMode: Text.Wrap; text: "C++Ay " + Qt.application.version + " · native C++20 / Qt Quick\n\nPT2, PT3, STC, PSG and YM3 decoding and AY/YM rendering ported from Sergey Bulba’s AY_Emul source. Chip amplitude tables credited to Hacker KAY.\n\nIndependent audio measurements and supported formats are documented in the project repository." }
    }
}
