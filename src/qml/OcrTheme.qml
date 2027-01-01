pragma Singleton

import QtQuick

QtObject {
    // One hue per block kind; fill = ~6% translucency, outer/inner = the
    // double frame around the box.
    readonly property color overlayTextOuter: "#2E7D32"
    readonly property color overlayTextInner: "#E8F5E9"
    readonly property color overlayTextFill: "#102E7D32"
    readonly property color overlayTableOuter: "#8E24AA"
    readonly property color overlayTableInner: "#F3E5F5"
    readonly property color overlayTableFill: "#108E24AA"
    readonly property color overlayFormulaOuter: "#EF6C00"
    readonly property color overlayFormulaInner: "#FFF3E0"
    readonly property color overlayFormulaFill: "#10EF6C00"
    readonly property color overlayImageOuter: "#2196F3"
    readonly property color overlayImageInner: "#FFFFFF"
    readonly property color overlayImageFill: "#102194F3"
    // Service blocks (running heads/feet, page numbers): page furniture, not
    // content — grey so they never read as a text block.
    readonly property color overlayServiceOuter: "#757575"
    readonly property color overlayServiceInner: "#D9D9D9"
    readonly property color overlayServiceFill: "#10757575"
}
