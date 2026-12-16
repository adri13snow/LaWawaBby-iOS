import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// FX LAB: efectos en tiempo real. Todo suena en ~100 ms.
Item {
    id: root

    Flickable {
        id: flick
        anchors.fill: parent
        contentWidth: width
        contentHeight: col.implicitHeight + Theme.safeTop + 24
        boundsBehavior: Flickable.StopAtBounds
        // ni el pad XY ni los pads momentáneos deben competir con el scroll
        interactive: !(Controller.xyActive || Controller.tunnelHeld || Controller.throwHeld || Controller.brakeHeld)
        clip: true

        ColumnLayout {
            id: col
            x: Theme.gutter
            y: Theme.safeTop
            width: root.width - Theme.gutter * 2
            spacing: 14

            RowLayout {
                Layout.fillWidth: true
                ColumnLayout {
                    spacing: 0
                    Text { text: "FX LAB"; color: Theme.text; font.family: Theme.display; font.pixelSize: 26; font.bold: true; font.letterSpacing: 3 }
                    Text { text: "SOUND CONTROL"; color: Theme.violet; font.pixelSize: 10; font.letterSpacing: 4 }
                }
                Item { Layout.fillWidth: true }
                NeonButton {
                    implicitWidth: 86; implicitHeight: 36
                    text: "RESET"
                    primary: false
                    accent: Theme.textDim
                    onClicked: Controller.resetFx()
                }
            }

            Text {
                visible: Audio.title.length === 0
                Layout.fillWidth: true
                text: "Load a song in the Garage to hear the effects."
                color: Theme.amber
                font.pixelSize: 11
                wrapMode: Text.Wrap
            }

            // Presets
            Flickable {
                Layout.fillWidth: true
                Layout.preferredHeight: 38
                contentWidth: presetRow.implicitWidth
                boundsBehavior: Flickable.StopAtBounds
                clip: true
                Row {
                    id: presetRow
                    spacing: 8
                    Repeater {
                        model: Controller.presets
                        NeonFrame {
                            readonly property bool on: Controller.presetIndex === index
                            width: chipText.implicitWidth + 28
                            height: 34
                            radius: 17
                            accent: Theme.violet
                            intensity: on ? 0.8 : 0.0
                            fill: on ? Theme.alpha(Theme.violet, 0.25) : Theme.panel
                            Text {
                                id: chipText
                                anchors.centerIn: parent
                                text: modelData.name
                                color: parent.on ? Theme.text : Theme.textDim
                                font.pixelSize: 10
                                font.bold: true
                                font.letterSpacing: 2
                            }
                            TapHandler { onTapped: Controller.applyPreset(index) }
                        }
                    }
                }
            }

            XYPad {
                Layout.fillWidth: true
                Layout.preferredHeight: Math.max(190, Math.min(280, root.height * 0.28))
            }

            // Pads momentáneos
            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                HoldPad {
                    Layout.fillWidth: true
                    label: "TUNNEL"; hint: "reverb + dark"
                    accent: Theme.cyan
                    onActiveChanged: Controller.tunnelHeld = active
                }
                HoldPad {
                    Layout.fillWidth: true
                    label: "ECHO THROW"; hint: "hold to fling"
                    accent: Theme.magenta
                    onActiveChanged: Controller.throwHeld = active
                }
                HoldPad {
                    Layout.fillWidth: true
                    label: "BRAKE"; hint: "tape stop"
                    accent: Theme.amber
                    onActiveChanged: Controller.brakeHeld = active
                }
            }

            // Faders
            NeonFrame {
                Layout.fillWidth: true
                implicitHeight: 230
                accent: Theme.violet
                intensity: 0.1
                Row {
                    anchors { fill: parent; margins: 12 }
                    readonly property real cell: width / 5
                    NeonSlider {
                        width: parent.cell; height: parent.height
                        label: "FILTER"; accent: Theme.cyan; bipolar: true
                        from: -1; to: 1; value: Controller.baseFilter
                        valueText: Math.abs(Controller.baseFilter) < 0.02 ? "OFF" : (Controller.baseFilter < 0 ? "LP " : "HP ") + Math.round(Math.abs(Controller.baseFilter) * 100)
                        onMoved: (v) => Controller.setBase("baseFilter", v)
                    }
                    NeonSlider {
                        width: parent.cell; height: parent.height
                        label: "BASS"; accent: Theme.mint; bipolar: true
                        from: -6; to: 12; value: Controller.baseBass
                        valueText: (Controller.baseBass > 0 ? "+" : "") + Controller.baseBass.toFixed(1) + " dB"
                        onMoved: (v) => Controller.setBase("baseBass", v)
                    }
                    NeonSlider {
                        width: parent.cell; height: parent.height
                        label: "WIDTH"; accent: Theme.violet
                        from: 0; to: 2; value: Controller.baseWidth
                        valueText: Math.round(Controller.baseWidth * 100) + "%"
                        onMoved: (v) => Controller.setBase("baseWidth", v)
                    }
                    NeonSlider {
                        width: parent.cell; height: parent.height
                        label: "ECHO"; accent: Theme.magenta
                        from: 0; to: 1; value: Controller.baseEcho
                        valueText: Math.round(Controller.baseEcho * 100) + "%"
                        onMoved: (v) => Controller.setBase("baseEcho", v)
                    }
                    NeonSlider {
                        width: parent.cell; height: parent.height
                        label: "REVERB"; accent: Theme.amber
                        from: 0; to: 1; value: Controller.baseReverb
                        valueText: Math.round(Controller.baseReverb * 100) + "%"
                        onMoved: (v) => Controller.setBase("baseReverb", v)
                    }
                }
            }
        }
    }
}
