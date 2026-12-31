export function pullout() {
  const sizes = [
    ["Opening", "22 3/8 in", "Between slide mounting faces"],
    ["LeftSlide", "1/2 in", "Left slide allowance"],
    ["RightSlide", "1/2 in", "Right slide allowance"],
    ["OutsideDepth", "20 in", "Full side length"],
    ["WallHeight", "3 in", "All four walls"],
    ["Stock", "3/4 in", "Measured wall stock"],
    ["LeftWall", "=Stock", "Left thickness"],
    ["RightWall", "=Stock", "Right thickness"],
    ["FrontWall", "=Stock", "Front thickness"],
    ["BackWall", "=Stock", "Back thickness"],
    ...["Left", "Right", "Front", "Back"].map(face =>
      [face + "Recess", "1/4 in", face + " inside face · penetration (zero for butt)"]),
    ["GrooveOffset", "1/4 in", "Lower edge above wall bottom"],
    ["GrooveWidth", "1/2 in", "Across groove, vertically"],
    ["PanelStock", "1/2 in", "Measured OSB thickness"],
    ["WidthClearance", "0 in", "Total across width"],
    ["DepthClearance", "0 in", "Total across depth"],
    ["OutsideWidth", "=Opening - LeftSlide - RightSlide", "Outside width"],
    ["ClearWidth", "=OutsideWidth - LeftWall - RightWall", "Between sides"],
    ["ClearDepth", "=OutsideDepth - FrontWall - BackWall", "Between ends"],
    ["PanelWidth", "=ClearWidth + LeftRecess + RightRecess - WidthClearance", "OSB across"],
    ["PanelDepth", "=ClearDepth + FrontRecess + BackRecess - DepthClearance", "OSB front to back"],
  ];
  return {
    version: 1, name: "Workbench pullout — recessed OSB bottom",
    scratchpads: [{ name: "Start here", text: [
      "# Workbench pullout — recessed OSB bottom",
      "# Example dimensions. Correct the opening between mounting faces, then the measured wall stock in Sizes.",
      "# Full-length sides surround the ends. Groove all four inside faces. For side grooves only set FrontRecess and BackRecess to 0 in.",
      "# Zero clearance is an arithmetic example. Set allowances for your slides and material. Use uniform wall stock for paired cuts.",
      "# Read-only snapshots from Sizes. Edit B24 there to try subtracting both recesses, then undo.",
      "outside = Sizes.OutsideWidth", "between = Sizes.ClearWidth", "bottom = Sizes.PanelWidth",
    ].join("\n") }],
    sheets: [
      { name: "Sizes", formulas: true, rows: [["Dimension", "Value", "Operation"], ...sizes],
        aliases: Object.fromEntries(sizes.map(([name], i) => ["B" + (i + 2), name])) },
      { name: "Parts", formulas: true, view: "cutlist", rows: [
        ["Part", "Material", "Length", "Width", "Thickness", "Quantity", "Completed"],
        ["Sides", "Wood", "=Sizes.OutsideDepth", "=Sizes.WallHeight", "=Sizes.Stock", "2", "0"],
        ["Front and back", "Wood", "=Sizes.ClearWidth", "=Sizes.WallHeight", "=Sizes.Stock", "2", "0"],
        ["Bottom", "OSB", "=Sizes.PanelWidth", "=Sizes.PanelDepth", "=Sizes.PanelStock", "1", "0"],
      ] },
      { name: "Workshop", formulas: true, view: "checklist", rows: [
        ["Task", "Quantity", "Completed", "Notes"],
        ["Measure stock and slides", "1", "FALSE", "Enter actual sizes and fitting clearance in Sizes."],
        ["Groove inside faces", "1", "FALSE", "Use each Recess depth, GrooveWidth and GrooveOffset from Sizes. Skip zero depths."],
        ["Dry fit", "1", "FALSE", "Check both sections and the slide travel."],
      ] },
      { name: "Checks", formulas: true, rows: [
        ["Enabled", "Name", "Condition", "Message"],
        ["FALSE", "Bottom width", "=Sizes.PanelWidth > Sizes.ClearWidth", "I want the bottom wider than the space between the sides."],
      ] },
    ],
  };
}

function variant(title, corner, overrides, quarter = false) {
  const plan = pullout();
  plan.name = title;
  const [sizes, parts, workshop] = plan.sheets;
  const pad = plan.scratchpads[0];
  pad.text = ["# " + title, "# " + corner,
    "# Edit Sizes for measured stock and hardware. Each Recess sets bottom retention independently.",
    "# Zero clearance is for arithmetic only. Test the joint in scrap.",
    "between = Sizes.ClearWidth", "bottom = Sizes.PanelWidth"].join("\n");
  for (const row of sizes.rows) if (Object.hasOwn(overrides, row[0])) row[1] = overrides[row[0]];
  workshop.rows.splice(2, 0, ["Prepare corners", "1", "FALSE", corner]);
  if (quarter) {
    sizes.rows.push(["Joint", "1/4 in", "Fixed setup for true half-inch stock"],
                    ["EndLength", "=ClearWidth + 2 * Joint", "Includes both tongues"]);
    sizes.aliases.B26 = "Joint";
    sizes.aliases.B27 = "EndLength";
    parts.rows[2][2] = "=Sizes.EndLength";
    parts.rows[3][1] = "Plywood";
  }
  return plan;
}

const sidesOnly = { FrontRecess: "0 in", BackRecess: "0 in" };
const butt = "Butt the ends between full sides. Use uniform ¾ in walls. The bottom slides into side grooves only.";
const deep = Object.fromEntries(["Left","Right","Front","Back"].map(face => [face+"Recess", "1/2 in"]));
export const plans = {
  WorkbenchPullout: pullout,
  ButtBox: () => variant("Butt-joint box", butt, sidesOnly),
  PocketBox: () => variant("Pocket-hole box", butt +
    " Drill pockets on the ends away from bottom grooves. Check jig settings and screw length on scrap. Holes are not modeled.", sidesOnly),
  DeepRecess: () => variant("Half-inch recess", "Butt corners in 1 in walls. Half-inch penetration leaves half an inch behind each groove.",
    { Stock: "1 in", ...deep }),
  QuarterJoint: () => variant("Quarter-quarter-quarter box",
    "True ½ in walls only. Cut a ¼ in wide, ¼ in deep dado ¼ in from both ends of each side. Rabbet the outer face at both ends of front and back to leave inner ¼ in tongues.",
    { Stock: "1/2 in", PanelStock: "1/4 in", GrooveWidth: "1/4 in" }, true),
};
