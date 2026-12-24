import QtQuick
Item {
    property bool compareStandard: false
    property bool hideUi: false
    property bool preview: false
    property bool running: true
    Rectangle { anchors.fill: parent; color: "#050807"; visible: !parent.preview }
    Image { id: im; x: parent.preview ? 0 : Layout.mainRect.x; y: parent.preview ? 0 : Layout.mainRect.y; width: parent.preview ? parent.width : Layout.mainRect.width; height: parent.preview ? parent.height : Layout.mainRect.height; source: mockPicture; fillMode: Image.PreserveAspectCrop; smooth: !parent.compareStandard }
    Image { visible: !parent.preview && Layout.hasSecond; x: Layout.secondRect.x; y: Layout.secondRect.y; width: Layout.secondRect.width; height: Layout.secondRect.height; source: mockSecond; fillMode: Image.PreserveAspectCrop }
}
