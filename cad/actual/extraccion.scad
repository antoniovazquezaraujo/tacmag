// ACTUAL — acople rígido extraíble con huecos hembra.
// variant: "pareja" (defecto) | "3x3" centro levantado extract_lift
include <comun.scad>
variant = "pareja"; // [pareja, 3x3]
if (variant == "3x3")
    rigid_3x3(full = true, center_lift = extract_lift, holes = true);
else rigid_pair(full = true, holes = true);
