import QtQuick

Rectangle {
    id: tape
    required property var dataSet
    required property int divisions
    objectName: "ruler"
    // At full zoom leave room for the nearest inch label on either side of a midpoint.
    readonly property real maxScale: Math.max(160, width-96)
    readonly property real scaleInches: Math.min(Math.max(166,divisions*6),maxScale/1.6)*zoom
    property real zoom: 1
    readonly property real markX: width/2
    readonly property real exactX: markX-(dataSet.delta || 0)*scaleInches
    readonly property real origin: markX-(dataSet.offset || 0)*scaleInches
    height: 115
    color: "#ffd400"
    radius: 5
    clip: true
    Accessible.role: Accessible.Graphic
    Accessible.name: "Tape mark " + (dataSet.mark || "") + ", difference " + (dataSet.difference || "")
    Canvas {
        id: ticks
        anchors.fill: parent
        onWidthChanged: requestPaint()
        Connections {
            target: tape
            function onDataSetChanged() { ticks.requestPaint() }
            function onDivisionsChanged() { ticks.requestPaint() }
            function onScaleInchesChanged() { ticks.requestPaint() }
        }
        onPaint: {
            const c=getContext("2d")
            c.clearRect(0,0,width,height)
            if (!tape.dataSet.labels) return
            const d=tape.divisions, step=tape.scaleInches/d
            c.fillStyle="#202124"
            c.textAlign="center"
            c.font="bold 27px sans-serif"
            for (let k=Math.ceil(-tape.origin/step); k<=(width-tape.origin)/step; k++) {
                const x=Math.round(tape.origin+k*step)
                const part=Math.abs(k%d)*64/d
                const h=!part?54:part%32===0?42:part%16===0?33:part%8===0?25:part%4===0?18:part%2===0?13:9
                const w=!part?4:h>=33?2:1
                c.fillRect(x-Math.floor(w/2),0,w,h)
                if (!part) {
                    const label=tape.dataSet.labels[10+k/d]
                    if (label!==undefined) {
                        const half=c.measureText(label).width/2+2
                        if (x>=half && x<=width-half) c.fillText(label,x,83)
                    }
                }
            }
            if (tape.dataSet.between) {
                const x=tape.exactX
                c.fillStyle="#123957"
                c.fillRect(x-1,49,2,50)
                c.beginPath()
                c.moveTo(x,94); c.lineTo(x+6,101); c.lineTo(x,108); c.lineTo(x-6,101)
                c.closePath(); c.fill()
            }
            const m=tape.markX
            c.fillStyle="#c32126"
            c.fillRect(m-2,0,4,50)
            c.beginPath()
            c.moveTo(m,57); c.lineTo(m-9,45); c.lineTo(m+9,45)
            c.closePath(); c.fill()
        }
    }
}
