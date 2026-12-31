import QtQuick

Canvas {
    id: canvas
    required property var bridge
    required property var scene
    Item {
        id: orbitLayer
        anchors.fill: parent
        visible: canvas.axis === "orbit" && Object.keys(canvas.scene).length > 0
        property var surface: null
        Component.onCompleted: surface = canvas.bridge.surface(orbitLayer)
    }
    required property var settings
    required property string selected
    signal picked(string name)
    property string axis: settings.axis || "width"
    property real zoom: settings.zoom || 1
    property real panX: 0
    property real panY: 0
    property real yaw: -0.48
    property real pitch: 0.56
    property var hidden: []
    property bool transparent: false
    property bool explode: false
    property bool measuring: false
    property string measurement: ""
    property var first: null
    property var polygons: []
    property var frame: null
    property real scaleFactor: 1
    property int edge: 0
    onSceneChanged: { first=null;measurement="";if (!Object.keys(scene).length) frame=null; requestPaint() }
    onSelectedChanged: requestPaint()
    onHiddenChanged: { first=null;measurement="";requestPaint() }
    onTransparentChanged: requestPaint()
    onExplodeChanged: requestPaint()
    onMeasuringChanged: { first=null;measurement="";requestPaint() }
    onAxisChanged: requestPaint()
    function reset() {
        zoom=settings.zoom || 1; panX=panY=edge=0
        yaw=-0.48;pitch=0.56; hidden=[]; explode=transparent=measuring=false
        frame=null
        requestPaint()
    }
    function closeUp(n) {
        reset()
        edge=n
        zoom=4
        requestPaint()
    }
    function inside(p,x,y) {
        let hit=false
        for(let i=0,j=p.length-1;i<p.length;j=i++) {
            const a=p[i], b=p[j]
            if ((a[1]>y)!==(b[1]>y) && x<(b[0]-a[0])*(y-a[1])/(b[1]-a[1])+a[0]) hit=!hit
        }
        return hit
    }
    function side(a,b,p) { return (b[0]-a[0])*(p[1]-a[1])-(b[1]-a[1])*(p[0]-a[0]) }
    function intersects(a,b,c,d) {
        return side(a,b,c)*side(a,b,d)<0 && side(c,d,a)*side(c,d,b)<0
    }
    function distance(p,a,b) {
        const x=b[0]-a[0],y=b[1]-a[1]
        const t=Math.min(1,Math.max(0,((p[0]-a[0])*x+(p[1]-a[1])*y)/(x*x+y*y||1)))
        return Math.hypot(p[0]-a[0]-t*x,p[1]-a[1]-t*y)
    }
    function choose(x,y) {
        if(axis==="orbit") { picked(orbitLayer.surface.pick(x,y));return }
        let nearest=null, best=12
        for(let i=polygons.length-1;i>=0;--i) {
            const poly=polygons[i], p=poly.points
            if(!measuring && inside(p,x,y)) { picked(poly.name);return }
            if(measuring) for(let j=1;j<p.length;++j) {
                const d=distance([x,y],p[j-1],p[j])
                if(d<best) { best=d; nearest=[p[j-1],p[j]] }
            }
        }
        if(!measuring) { picked("");return }
        if(!nearest) return
        if(first) {
            let mm=intersects(...first,...nearest)?0:Math.min(distance(first[0],...nearest),distance(first[1],...nearest),
                            distance(nearest[0],...first),distance(nearest[1],...first))/scaleFactor
            measurement="Section edge estimate   ·   "+mm.toFixed(3)+" mm   /   "+(mm/25.4).toFixed(4)+" in"
            first=null
        } else { first=nearest; measurement="Select the second edge" }
        requestPaint()
    }
    onPaint: {
        const ctx=getContext("2d")
        ctx.reset()
        ctx.fillStyle="#fffdf7"
        ctx.fillRect(0,0,width,height)
        polygons=[]
        const names=Object.keys(scene)
        if(!names.length || width<64 || height<36) return
        if(!frame) {
            let b=scene[names[0]].bounds.slice()
            for(const n of names) for(let k=0;k<3;++k) {
                b[k]=Math.min(b[k],scene[n].bounds[k])
                b[k+3]=Math.max(b[k+3],scene[n].bounds[k+3])
            }
            frame=b
        }
        const f=frame,orbit=axis==="orbit",u=axis==="depth"?1:0
        const mid=[(f[0]+f[3])/2,(f[1]+f[4])/2,(f[2]+f[5])/2]
        const span=f[u+3]-f[u],h=f[5]-f[2]
        const diagonal=Math.hypot(f[3]-f[0],f[4]-f[1],h)
        const s=zoom*Math.min((width-64)/(orbit?diagonal:span),(height-36)/(orbit?diagonal*.79:h))*(explode ? .74:1)
        scaleFactor=s
        const cx=width/2+panX-edge*(span*s/2-width*.18),cy=height/2+panY
        let out=[]
        for(const n of names) {
            if(hidden.includes(n)) continue
            const part=scene[n], b=part.bounds
            const offset=mid.map((m,i)=>explode?((b[i]+b[i+3])/2-m)*.32:0)
            function project(p) {
                const x=p[0]-mid[0]+offset[0],y=p[1]-mid[1]+offset[1],z=p[2]-mid[2]+offset[2]
                if(!orbit) return [cx+s*(u?y:x),cy-s*z,0]
                const back=x*Math.sin(yaw)+y*Math.cos(yaw)
                return [cx+s*(x*Math.cos(yaw)-y*Math.sin(yaw)),cy-s*(back*Math.sin(pitch)+z*Math.cos(pitch)),
                        s*(back*Math.cos(pitch)-z*Math.sin(pitch))]
            }
            if(orbit) {
                const vs=part.vertices.map(project)
                const color=settings.parts?.[n]?.color || "#668686"
                const stroke=n===selected?"#1c69df":(settings.changedParts||[]).includes(n)?"#c45316":"#183438"
                for(const t of part.triangles)
                    out.push([n,color,stroke,...vs[t[0]],...vs[t[1]],...vs[t[2]]])
            } else for(const wire of part[axis]) out.push({name:n,points:wire.map(project)})
        }
        if(orbit) {
            orbitLayer.surface.renderMesh(out,transparent)
            return
        }
        polygons=out
        for(const poly of out) {
            const n=poly.name,p=poly.points
            const color=settings.parts?.[n]?.color || "#668686"
            const stroke=n===selected?"#1c69df":(settings.changedParts||[]).includes(n)?"#c45316":"#183438"
            ctx.beginPath()
            ctx.moveTo(p[0][0],p[0][1])
            for(let i=1;i<p.length;++i) ctx.lineTo(p[i][0],p[i][1])
            ctx.closePath()
            ctx.globalAlpha=transparent ? .42:1
            ctx.fillStyle=color
            ctx.fill()
            ctx.globalAlpha=1
            ctx.strokeStyle=stroke
            ctx.lineWidth=n===selected?3:1.7
            ctx.stroke()
        }
        if(first) {
            ctx.strokeStyle="#2058ec";ctx.lineWidth=4;ctx.beginPath()
            ctx.moveTo(...first[0].slice(0,2));ctx.lineTo(...first[1].slice(0,2));ctx.stroke()
        }
    }
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        property real px
        property real py
        property bool moved
        onPressed: m=>{px=m.x;py=m.y;moved=false}
        onPositionChanged: m=>{
            if(!pressed) return
            if(Math.abs(m.x-px)+Math.abs(m.y-py)<2) return
            moved=true
            if(canvas.axis==="orbit" && (m.buttons & Qt.LeftButton)) {
                canvas.yaw+=(m.x-px)*.01;canvas.pitch=Math.max(-1.56,Math.min(1.56,canvas.pitch+(m.y-py)*.01))
            } else { canvas.panX+=m.x-px;canvas.panY+=m.y-py }
            canvas.first=null; px=m.x;py=m.y;canvas.requestPaint()
        }
        onReleased: m=>{ if(!moved) canvas.choose(m.x,m.y) }
        onWheel: w=>{
            canvas.first=null
            canvas.zoom=Math.min(40,Math.max(.15,canvas.zoom*Math.pow(1.16,w.angleDelta.y/120)))
            canvas.requestPaint()
        }
    }
}
