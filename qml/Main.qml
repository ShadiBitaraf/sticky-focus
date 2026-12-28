import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

ApplicationWindow {
    id: window
    width: 490
    height: window.compact ? 186 : 740
    minimumWidth: 450
    minimumHeight: window.compact ? 186 : 520
    visible: true
    title: "Sticky Focus"
    color: "#F7F5EF"
    font.family: Qt.platform.os === "osx" ? "Helvetica Neue" : "Sans Serif"
    font.pixelSize: 14
    flags: Qt.Window | (appController.onTop ? Qt.WindowStaysOnTopHint : 0)
    property bool compact: appController.collapsed && appController.error.length === 0
    property bool closeWithoutSaving: false
    property string editId: ""
    property string parentId: ""
    property string deleteId: ""
    property string deleteLabel: ""

    function openEditor(id, parent, group) {
        editId = id
        parentId = parent
        const info = id.length ? appController.taskInfo(id) : null
        titleField.text = info ? info.title : ""
        groupBox.checked = info ? info.isGroup : group
        targetField.value = info ? info.target : 1
        editor.open()
        titleField.forceActiveFocus()
    }
    function submitTask() {
        const ok = editId.length
            ? appController.editTask(editId, titleField.text, groupBox.checked ? 1 : targetField.value)
            : appController.addTask(titleField.text, groupBox.checked ? 1 : targetField.value, parentId, groupBox.checked)
        if (ok) editor.close()
    }
    function confirmDelete(id) {
        deleteId = id
        const info = appController.taskInfo(id)
        deleteLabel = info.title + (info.children > 0 ? " and its " + info.children + " subtasks" : "")
        deleteDialog.open()
    }
    onClosing: function(close) {
        if (!closeWithoutSaving && !appController.prepareClose()) {
            close.accepted = false
            closeDialog.open()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            ColumnLayout {
                spacing: 1
                Label { text: "STICKY FOCUS"; color: "#315842"; font.bold: true; font.letterSpacing: 2; font.pixelSize: 13 }
                Label { text: "A little progress, made visible."; color: "#6C746B"; font.pixelSize: 12; visible: !window.compact }
            }
            Item { Layout.fillWidth: true }
            ToolButton {
                text: appController.onTop ? "Pinned" : "Pin"
                enabled: appController.writable
                onClicked: appController.setOnTop(!appController.onTop)
                Accessible.name: "Keep this window on top"
                ToolTip.visible: hovered
                ToolTip.text: "Keep this window above other windows"
            }
            ToolButton {
                text: window.compact ? "Expand" : "Collapse"
                enabled: appController.writable
                onClicked: appController.setCollapsed(!window.compact)
                Accessible.name: text + " notebook"
            }
        }

        Rectangle {
            objectName: "focusPanel"
            Layout.fillWidth: true
            implicitHeight: window.compact ? 85 : 144
            radius: 16
            color: "#244D38"
            border.color: "#193C2A"
            border.width: 1
            RowLayout {
                anchors.fill: parent
                anchors.margins: 14
                spacing: 14
                Canvas {
                    id: plant
                    visible: !window.compact
                    Layout.preferredWidth: 66
                    Layout.preferredHeight: 104
                    property int growth: Math.min(appController.sessions, 4)
                    onGrowthChanged: requestPaint()
                    onPaint: {
                        const ctx = getContext("2d")
                        ctx.clearRect(0, 0, width, height)
                        ctx.fillStyle = "#D3A17E"
                        ctx.beginPath(); ctx.moveTo(15, 77); ctx.lineTo(51, 77); ctx.lineTo(46, 100); ctx.lineTo(20, 100); ctx.closePath(); ctx.fill()
                        ctx.fillStyle = "#E5D6B8"; ctx.fillRect(13, 74, 40, 5)
                        ctx.fillStyle = "#AAD18A"; ctx.strokeStyle = "#AAD18A"; ctx.lineWidth = 3
                        if (growth === 0) {
                            ctx.beginPath(); ctx.ellipse(29, 66, 9, 6); ctx.fill()
                        } else {
                            const top = 62 - growth * 10
                            ctx.beginPath(); ctx.moveTo(33, 76); ctx.lineTo(33, top); ctx.stroke()
                            for (let i = 0; i < growth; ++i) {
                                const y = 58 - i * 10
                                ctx.beginPath(); ctx.ellipse(i % 2 === 0 ? 16 : 33, y, 17, 9); ctx.fill()
                            }
                        }
                    }
                    Accessible.name: "Plant growth: " + appController.sessions + " completed focus sessions"
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    Label {
                        text: appController.timerState === "completed" ? "SESSION COMPLETE" : appController.timerState.toUpperCase()
                        color: "#E1EEDB"; font.pixelSize: 11; font.letterSpacing: 1
                        visible: !window.compact
                    }
                    Label { objectName: "timerDigits"; text: appController.timeText; font.pixelSize: window.compact ? 28 : 39; font.weight: Font.DemiBold; color: "#FFFFFF" }
                    Label { text: appController.sessions + (appController.sessions === 1 ? " focus session grown" : " focus sessions grown"); color: "#E1EEDB"; font.pixelSize: 11; visible: !window.compact }
                }
                ColumnLayout {
                    spacing: 2
                    FocusButton {
                        primary: true
                        onDarkSurface: true
                        text: appController.timerState === "running" ? "Pause" : appController.timerState === "paused" ? "Resume" : appController.timerState === "completed" ? "Again" : "Focus"
                        enabled: appController.writable
                        onClicked: appController.timerState === "running" ? appController.pauseTimer() : appController.startTimer()
                        Accessible.name: text + " focus timer"
                    }
                    FocusButton { onDarkSurface: true; text: "Reset"; flat: true; visible: !window.compact; enabled: appController.writable; onClicked: appController.resetTimer() }
                }
            }
        }

        RowLayout {
            visible: !window.compact
            Label { text: "Session length"; color: "#5E675D" }
            SpinBox {
                objectName: "durationInput"
                editable: true
                Layout.preferredWidth: 130
                from: 1; to: 180; value: appController.durationMinutes
                enabled: appController.writable && appController.timerState !== "running" && appController.timerState !== "paused"
                onValueModified: appController.setDurationMinutes(value)
                Accessible.name: "Focus duration in minutes"
            }
            Label { text: "min"; color: "#6C746B" }
            Item { Layout.fillWidth: true }
        }

        Label {
            visible: !window.compact && (appController.timerState === "running" || appController.timerState === "paused")
            Layout.fillWidth: true
            text: "Reset the timer to change the session length."
            color: "#344E3C"
            font.pixelSize: 12
            wrapMode: Text.Wrap
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: errorContent.implicitHeight + 20
            color: "#F6E7D9"; radius: 10
            visible: appController.error.length > 0
            ColumnLayout {
                id: errorContent
                anchors.fill: parent; anchors.margins: 10
                Label { text: appController.error; wrapMode: Text.Wrap; Layout.fillWidth: true; color: "#6C4127"; font.pixelSize: 12; textFormat: Text.PlainText }
                RowLayout {
                    FocusButton { text: "Retry save"; visible: appController.dirty && appController.writable; onClicked: appController.retrySave() }
                    FocusButton { text: "Recover notebook"; visible: appController.recoveryAvailable; onClicked: recoveryDialog.open() }
                    FocusButton { text: "Expand to review"; visible: window.compact && appController.writable; onClicked: appController.setCollapsed(false) }
                }
            }
        }

        RowLayout {
            visible: !window.compact
            Layout.fillWidth: true
            Label { text: "YOUR SMALL STEPS"; color: "#52614F"; font.bold: true; font.pixelSize: 11; font.letterSpacing: 1 }
            Item { Layout.fillWidth: true }
            FocusButton { objectName: "addGroupButton"; text: "+ Group"; enabled: appController.writable; onClicked: window.openEditor("", "", true) }
            FocusButton { objectName: "addTaskButton"; primary: true; text: "+ Task"; enabled: appController.writable; onClicked: window.openEditor("", "", false) }
        }

        ListView {
            id: taskList
            visible: !window.compact
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 8
            model: appController.tasks
            ScrollBar.vertical: ScrollBar { }
            Label {
                anchors.centerIn: parent
                visible: appController.taskCount === 0
                text: "Start with one small task.\nTry “Apply to jobs” with a target of 10."
                horizontalAlignment: Text.AlignHCenter
                color: "#7B8275"; lineHeight: 1.5
            }
            delegate: Rectangle {
                id: card
                required property string taskId
                required property string title
                required property int target
                required property int progress
                required property bool isGroup
                required property bool isCollapsed
                required property int depth
                required property bool done
                required property int childrenCount
                width: taskList.width - 4
                height: 80
                radius: 11
                color: isGroup ? "#EDEDE3" : "#FFFFFF"
                border.color: "#E2E3D9"
                RowLayout {
                    anchors.fill: parent; anchors.margins: 10
                    anchors.leftMargin: 10 + card.depth * 16
                    spacing: 7
                    ToolButton {
                        text: card.isGroup ? (card.isCollapsed ? "▸" : "▾") : card.done ? "✓" : card.target > 1 ? "+" : "○"
                        enabled: appController.writable
                        onClicked: {
                            if (card.isGroup) appController.collapseGroup(card.taskId, !card.isCollapsed)
                            else if (card.target > 1) appController.adjust(card.taskId, card.done ? -1 : 1)
                            else appController.setComplete(card.taskId, !card.done)
                        }
                        Accessible.name: card.isGroup ? "Toggle subtasks for " + card.title : card.target > 1 ? "Change progress one step for " + card.title : "Toggle completion for " + card.title
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        Label {
                            text: card.title
                            textFormat: Text.PlainText
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            font.strikeout: card.done
                            color: card.done ? "#7B8275" : "#2E3F30"
                            font.bold: card.isGroup
                            ToolTip.visible: titleHover.containsMouse
                            ToolTip.text: card.title
                            MouseArea { id: titleHover; anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.NoButton }
                        }
                        ProgressBar {
                            Layout.fillWidth: true
                            visible: !card.isGroup && card.target > 1
                            from: 0; to: card.target; value: card.progress
                            Accessible.name: "Progress for " + card.title
                        }
                        Label {
                            text: card.isGroup ? card.childrenCount + " subtasks" : card.progress + " / " + card.target
                            color: "#78816E"; font.pixelSize: 11
                        }
                    }
                    ToolButton {
                        text: "−"; visible: !card.isGroup && card.target > 1
                        enabled: appController.writable && card.progress > 0
                        onClicked: appController.adjust(card.taskId, -1)
                        Accessible.name: "Decrease progress for " + card.title
                    }
                    ToolButton {
                        text: "+"; visible: !card.isGroup && card.target > 1
                        enabled: appController.writable && card.progress < card.target
                        onClicked: appController.adjust(card.taskId, 1)
                        Accessible.name: "Increase progress for " + card.title
                    }
                    ToolButton {
                        text: "⋯"; enabled: appController.writable
                        onClicked: actions.open()
                        Accessible.name: "Actions for " + card.title
                        Menu {
                            id: actions
                            MenuItem { text: "Edit"; onTriggered: window.openEditor(card.taskId, "", card.isGroup) }
                            MenuItem { text: "Add subtask"; visible: card.isGroup; height: visible ? implicitHeight : 0; onTriggered: window.openEditor("", card.taskId, false) }
                            MenuSeparator { }
                            MenuItem { text: "Delete…"; onTriggered: window.confirmDelete(card.taskId) }
                        }
                    }
                }
            }
        }

        Label {
            visible: !window.compact
            text: appController.saveStatus + "  ·  " + appController.taskCount + " tasks"
            Layout.fillWidth: true
            color: appController.dirty ? "#9A5F2E" : "#7B8275"
            font.pixelSize: 11
            elide: Text.ElideRight
            ToolTip.visible: footerHover.containsMouse
            ToolTip.text: appController.dataPath
            MouseArea { id: footerHover; anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.NoButton }
        }
    }

    Dialog {
        id: editor
        objectName: "taskEditor"
        anchors.centerIn: parent
        width: Math.min(window.width - 40, 420)
        modal: true
        title: window.editId.length ? "Edit your task" : window.parentId.length ? "Add a subtask" : "Make a small plan"
        contentItem: ColumnLayout {
            spacing: 12
            Label { text: "What would you like to do?" }
            TextField {
                id: titleField
                objectName: "taskTitleField"
                Layout.fillWidth: true
                maximumLength: 200
                placeholderText: "Apply to jobs"
                onAccepted: window.submitTask()
                Accessible.name: "Task title"
            }
            CheckBox { id: groupBox; text: "Group with subtasks"; visible: !window.editId.length && !window.parentId.length }
            RowLayout {
                visible: !groupBox.checked
                Label { text: "Target" }
                SpinBox { id: targetField; objectName: "taskTargetInput"; from: 1; to: 10000; value: 1; editable: true; Accessible.name: "Task target" }
                Label { text: "steps"; color: "#6C746B" }
            }
            Label {
                visible: appController.error.length > 0
                text: appController.error; textFormat: Text.PlainText; wrapMode: Text.Wrap
                Layout.fillWidth: true; color: "#8A4F32"; font.pixelSize: 12
            }
            RowLayout {
                Item { Layout.fillWidth: true }
                FocusButton { text: "Cancel"; onClicked: editor.close() }
                FocusButton { objectName: "saveTaskButton"; primary: true; text: "Save task"; enabled: titleField.text.trim().length > 0 && appController.writable; onClicked: window.submitTask() }
            }
        }
    }

    Dialog {
        id: deleteDialog
        anchors.centerIn: parent
        width: Math.min(window.width - 40, 410)
        modal: true; title: "Delete this task?"
        standardButtons: Dialog.Cancel | Dialog.Ok
        contentItem: Label { text: window.deleteLabel + " will be removed. This cannot be undone."; textFormat: Text.PlainText; wrapMode: Text.Wrap }
        onAccepted: appController.removeTask(window.deleteId)
    }
    Dialog {
        id: recoveryDialog
        anchors.centerIn: parent
        width: Math.min(window.width - 40, 410)
        modal: true; title: "Preserve and start fresh?"
        standardButtons: Dialog.Cancel | Dialog.Ok
        contentItem: Label { text: "The original file will be renamed to a recovery copy in the same folder. A new empty notebook will be created. The original is kept for manual recovery."; wrapMode: Text.Wrap }
        onAccepted: appController.backupAndReset()
    }
    Dialog {
        id: closeDialog
        anchors.centerIn: parent
        width: Math.min(window.width - 40, 410)
        modal: true; title: "Your latest changes are not saved"
        contentItem: ColumnLayout {
            Label { text: "Keep the app open and retry saving, or close and lose changes made since the last successful save."; wrapMode: Text.Wrap; Layout.fillWidth: true }
            FocusButton { text: "Keep open"; onClicked: closeDialog.close() }
            FocusButton { text: "Retry and close"; onClicked: { if (appController.retrySave()) { window.closeWithoutSaving = true; window.close() } } }
            FocusButton { text: "Close without saving"; onClicked: { window.closeWithoutSaving = true; window.close() } }
        }
    }
    Connections {
        target: appController
        function onSessionCompleted() { completionToast.open() }
    }
    Popup {
        id: completionToast
        anchors.centerIn: parent
        width: 320
        padding: 20
        modal: false
        contentItem: ColumnLayout {
            Label { text: "A little growth. Well done."; font.bold: true; color: "#315842" }
            Label { text: "Your focus session is complete." }
            FocusButton { text: "Thank you"; onClicked: completionToast.close() }
        }
        Timer { interval: 6000; running: completionToast.visible; onTriggered: completionToast.close() }
    }
}
