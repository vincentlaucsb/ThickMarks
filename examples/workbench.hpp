#pragma once
#include <thickmarks/views.hpp>
namespace thickmarks {
inline Project workbench() {
    Project p;
    p.name = "Workbench";
    p.add("Design Calculations", false,
          "# Drawer cabinet\n\n# Opening between the sides\n"
          "outside = Parameters.CabinetWidth\nside = Parameters.PlywoodThickness\nopening = "
          "outside - 2 * side\n"
          "slideClearance = 1/2 in\n"
          "boxWidth = opening - 2 * slideClearance\n\n"
          "# Leave room for the back and cables\n"
          "sideLength = Parameters.CabinetDepth - 2 in");
    auto& parameters = p.add(
        "Parameters", true,
        "Parameter,Value,Notes\nCabinet width,14 3/16 in,Outside\nCabinet depth,24 in,Outside\n"
        "Plywood,3/4 in,Case sides\nDrawers,3,Count");
    parameters.alias({1, 1}, "CabinetWidth");
    parameters.alias({2, 1}, "CabinetDepth");
    parameters.alias({3, 1}, "PlywoodThickness");
    parameters.alias({4, 1}, "Drawers");
    auto& parts = p.add("Drawer Cut List", true,
                        "Part,Material,Length,Width,Thickness,Quantity,Completed\n"
                        "Drawer sides,Plywood,=Parameters.CabinetDepth - 2 in,5 in,1/2 "
                        "in,=Parameters.Drawers * 2,0\n"
                        "Drawer fronts,Plywood,=Parameters.CabinetWidth - 2 * "
                        "Parameters.PlywoodThickness - 1 in,5 in,3/4 in,=Parameters.Drawers,0\n"
                        "Drawer backs,Plywood,=C3,5 in,1/2 in,=Parameters.Drawers,0\n"
                        "Drawer bottoms,Plywood,=C2 - 1 in,11 in,1/4 in,=Parameters.Drawers,0");
    for (int row = 1; row < parts.sheet->rows(); ++row)
        parts.sheet->set({row, 6}, CounterField{"=COUNTER(" + label({row, 5}) + ")"}.encode());
    mapView(parts, "Workshop", "cutlist",
            {{"label", 0},
             {"material", 1},
             {"length", 2},
             {"width", 3},
             {"thickness", 4},
             {"quantity", 5},
             {"completed", 6}},
            true);
    auto& shopping = p.add("Hardware Shopping List", true,
                           "Item,Quantity,Completed,Notes,Remaining\n"
                           "Slide pairs,=Parameters.Drawers,1,Full extension,=B2-C2\n"
                           "Pulls,=Parameters.Drawers,0,Brass,=B3-C3\n"
                           "Mounting screws,=Parameters.Drawers * 8,8,Check length,=B4-C4");
    Mapping tasks{{"label", 0}, {"quantity", 1}, {"completed", 2}, {"notes", 3}};
    mapView(shopping, "Shopping", "checklist", tasks, true);
    auto& assembly = p.add("Assembly Checklist", true,
                           "Task,Quantity,Completed,Notes\n"
                           "Check cabinet opening,1,TRUE,Measure at top and bottom\n"
                           "Drill pocket holes,=Parameters.Drawers * 8,8,\n"
                           "Assemble drawers,=Parameters.Drawers,0,\n"
                           "Install slides,=Parameters.Drawers,0,\n"
                           "Apply polyurethane,3,0,Allow drying between coats\n"
                           "Check final fit,,FALSE,");
    mapView(assembly, "Assembly", "checklist", tasks, true);
    return p;
}
} // namespace thickmarks
