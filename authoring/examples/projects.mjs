export const designs = {
  "cigar-box": {
    name: "Cigar box",
    dimensions: { Width: 10, Depth: 7, Height: 3, Stock: 0.25, Gap: 0.0625 },
    notes:
      "Full-length front and back with ends between them. The base sits underneath. A loose inset lid rests on four ¼″ square cleats, one lid thickness below the rim. Gap is per edge.",
  },
  "drawer-cabinet": {
    name: "Drawer cabinet",
    dimensions: { Width: 24, Depth: 18, Height: 30, Stock: 0.75, SlideGap: 0.5, Drawers: 3 },
    notes:
      "Open back with full-height sides. Equal drawer openings, ½″ vertical play per drawer and 2″ behind each box. Allow SlideGap per side. Drawer ends fit between the sides, with the bottom underneath. Check your slides before cutting.",
  },
};

function plan(slug, changes, calculation, cuts, tasks) {
  const { name, dimensions, notes } = designs[slug];
  const parameters = {};
  for (const key of Object.keys(changes))
    if (!Object.hasOwn(dimensions, key)) throw new Error("Unknown dimension " + key);
  for (const [key, value] of Object.entries({ ...dimensions, ...changes })) {
    const count = key === "Drawers";
    if (
      !Number.isFinite(value) ||
      value < 0.001 ||
      value > 240 ||
      (count && (!Number.isInteger(value) || value > 12))
    )
      throw new Error(
        key + (count ? " must be a whole number from 1 to 12" : " must be 0.001–240 inches"),
      );
    parameters[key] = String(value) + (count ? "" : " in");
  }
  // Check the physical envelope of these two designs before offering a file.
  const { Width, Depth, Height, Stock, Gap, SlideGap, Drawers } = { ...dimensions, ...changes };
  if (slug === "cigar-box") {
    if (
      Width <= 2 * (Stock + Gap) ||
      Depth <= 2 * Stock + Math.max(0.5, 2 * Gap) ||
      Height <= 2 * Stock + 0.25
    )
      throw new Error("Increase the box dimensions to leave room for the stock, lid and cleats.");
  } else if (Depth <= 2 || Width <= 2 * (Stock + SlideGap) + 1 || Height <= 2 * Stock + 0.75 * Drawers) {
    throw new Error("Increase the case dimensions to leave room for the drawers and slides.");
  }
  return {
    version: 1,
    name,
    parameters,
    scratchpads: [
      {
        name: "Design",
        text:
          "# " + notes + "\n# Finished sizes. Allow extra stock for kerf and trimming.\n" + calculation,
      },
    ],
    sheets: [
      {
        name: "Parts",
        formulas: true,
        view: "cutlist",
        rows: [
          ["Part", "Material", "Length", "Width", "Thickness", "Quantity", "Completed"],
          ...cuts.map((row) => [...row, "0"]),
        ],
      },
      {
        name: "Assembly",
        formulas: true,
        view: "checklist",
        rows: [["Task", "Quantity", "Completed", "Notes"], ...tasks],
      },
    ],
  };
}

export function cigarBox(dimensions = {}) {
  return plan(
    "cigar-box",
    dimensions,
    "opening = Parameters.Width - 2 * Parameters.Stock\nlidWidth = opening - 2 * Parameters.Gap",
    [
      [
        "Front and back",
        "Cedar",
        "=Parameters.Width",
        "=Parameters.Height - Parameters.Stock",
        "=Parameters.Stock",
        "2",
      ],
      ["Ends", "Cedar", "=Parameters.Depth - 2 * E2", "=D2", "=E2", "2"],
      ["Base", "Plywood", "=C2", "=Parameters.Depth", "=E2", "1"],
      ["Lid", "Plywood", "=C2 - 2 * (E2 + Parameters.Gap)", "=C3 - 2 * Parameters.Gap", "=E2", "1"],
      ["Long cleats", "Cedar", "=C2 - 2 * E2", "1/4 in", "1/4 in", "2"],
      ["Short cleats", "Cedar", "=C3 - 2 * D6", "=D6", "=E6", "2"],
    ],
    [
      ["Fit cleats", "4", "0", 'Check ¼" stock, then dry fit.\nKeep the lid flush.'],
      ["Check lid clearance", "1", "FALSE", "Leave an even gap on all four edges."],
    ],
  );
}

export function drawerCabinet(dimensions = {}) {
  return plan(
    "drawer-cabinet",
    dimensions,
    "opening = Parameters.Width - 2 * Parameters.Stock\nboxWidth = opening - 2 * Parameters.SlideGap",
    [
      [
        "Top and base",
        "Plywood",
        "=Parameters.Width - 2 * Parameters.Stock",
        "=Parameters.Depth",
        "=Parameters.Stock",
        "2",
      ],
      ["Case sides", "Plywood", "=Parameters.Height", "=D2", "=E2", "2"],
      [
        "Drawer sides",
        "Plywood",
        "=D2 - 2 in",
        "=(C3 - 2 * E2) / Parameters.Drawers - 1/2 in - E6",
        "1/2 in",
        "=2 * Parameters.Drawers",
      ],
      ["Fronts and backs", "Plywood", "=C2 - 2 * (Parameters.SlideGap + E4)", "=D4", "=E4", "=F4"],
      [
        "Drawer bottoms",
        "Plywood",
        "=C2 - 2 * Parameters.SlideGap",
        "=C4",
        "1/4 in",
        "=Parameters.Drawers",
      ],
    ],
    [
      ["Square case", "1", "FALSE", "Check diagonals."],
      ["Install slide pairs", "=Parameters.Drawers", "0", "Verify the manufacturer’s clearance."],
    ],
  );
}

export const factories = { "cigar-box": cigarBox, "drawer-cabinet": drawerCabinet };
