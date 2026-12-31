"""Example model. All expressions here belong to the author of the FCStd."""
import re


def build(doc, quarter=False):
    def box(name, xyz, sizes):
        part = doc.addObject("Part::Box", name)
        for key, expr in zip(("Placement.Base.x", "Placement.Base.y", "Placement.Base.z",
                              "Length", "Width", "Height"), xyz + sizes):
            if expr:
                part.setExpression(key, re.sub(r"[A-Z][a-zA-Z]+", r"Spreadsheet.\g<0>", expr))
        return part

    def wall(name, origin, size, tool_origin, tool_size):
        base = box(name + "Blank", (*origin, None), (*size, "WallHeight"))
        cutter = box(name + "Slot", (*tool_origin, "GrooveOffset"), (*tool_size, "GrooveWidth"))
        tools = [cutter]
        if quarter:
            side = name in ("Left", "Right")
            for i in range(2):
                if side:
                    x = "LeftWall - Joint" if name == "Left" else "OutsideWidth - RightWall"
                    y = "Joint" if i == 0 else "OutsideDepth - 2 * Joint"
                else:
                    x = "LeftWall - Joint" if i == 0 else "LeftWall - 2 * Joint + EndLength"
                    y = None if name == "Front" else "OutsideDepth - Joint"
                tools.append(box(name + ("Dado" if side else "Rabbet") + str(i),
                                 (x, y, None), ("Joint", "Joint", "WallHeight")))
        for i, tool in enumerate(tools):
            label = name if i == len(tools)-1 else name + "Step" + str(i)
            cut = doc.addObject("Part::Cut", label)
            cut.Base, cut.Tool = base, tool
            base.Visibility = tool.Visibility = False
            base = cut

    # Overshoot into the opening, so zero penetration still has a valid tool.
    wall("Left", (None, None), ("LeftWall", "OutsideDepth"),
         ("LeftWall - LeftRecess", None), ("LeftRecess + 1 mm", "OutsideDepth"))
    wall("Right", ("OutsideWidth - RightWall", None), ("RightWall", "OutsideDepth"),
         ("OutsideWidth - RightWall - 1 mm", None), ("RightRecess + 1 mm", "OutsideDepth"))
    x, length = ("LeftWall - Joint", "EndLength") if quarter else ("LeftWall", "ClearWidth")
    wall("Front", (x, None), (length, "FrontWall"),
         (x, "FrontWall - FrontRecess"), (length, "FrontRecess + 1 mm"))
    wall("Back", (x, "OutsideDepth - BackWall"), (length, "BackWall"),
         (x, "OutsideDepth - BackWall - 1 mm"), (length, "BackRecess + 1 mm"))
    box("Bottom", (
        "(LeftWall - LeftRecess + OutsideWidth - RightWall + RightRecess - PanelWidth) / 2",
        "(FrontWall - FrontRecess + OutsideDepth - BackWall + BackRecess - PanelDepth) / 2",
        "GrooveOffset"), ("PanelWidth", "PanelDepth", "PanelStock"))
