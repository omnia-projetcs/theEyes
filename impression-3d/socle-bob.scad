// Bob - Waveshare ESP32-S3-Touch-LCD-1.85C-BOX-EN (30685).
// Select a part to export it in its print orientation.
part = "assemblage"; // [assemblage:Assembly, base:Base, facade:Bezel]

/* [Dimensions in mm] */
case_diameter = 58;
case_depth = 51.1;
cradle_diametral_clearance = 0.6;
glass_diameter = 50;
glass_diametral_clearance = 0.65;
screen_axis_height = 80;
// Thickness of the three pads between the bezel and the original black rim.
face_pad = 1.2;

/* [Hidden] */
$fn = 120;
eps = 0.02;
base_height = 7.5;
base_width = 84;
base_depth = 82;
base_front = -16;
cradle_start = 21;
cradle_end = case_depth - 2.1;
cradle_top = screen_axis_height - 13;
cradle_diameter = case_diameter + cradle_diametral_clearance;
facade_thickness = 5.2;
ring_diameter = 63.6;
pocket_diameter = glass_diameter + glass_diametral_clearance;
seat_depth = 1.7;
view_diameter = 47.8;
rear_view_diameter = 49.4;
mount_x = 25.5;
mount_z = 15;
mount_y = -face_pad;
mount_depth = 7;
screw_clearance = 3.4;

assert(pocket_diameter < ring_diameter - 4, "Bague trop mince");
assert(glass_diameter > view_diameter + 1, "Appui insuffisant pour le verre");
assert(cradle_end > 45, "Boîtier BOX requis pour le berceau et le passage de sangle");
assert(screen_axis_height - case_diameter / 2 - base_height >= 37,
       "Dégagement USB insuffisant sous l'écran");

module rounded_rect(w, h, r) {
    hull() for (x = [-w/2+r, w/2-r], y = [-h/2+r, h/2-r])
        translate([x, y]) circle(r=r, $fn=32);
}

module along_y(x, y, z) {
    translate([x, y, z]) rotate([-90, 0, 0]) children();
}

module along_x(x, y, z) {
    translate([x, y, z]) rotate([90, 0, 90]) children();
}

module foot() {
    translate([0, base_front + base_depth/2, 0]) {
        linear_extrude(base_height - 1.2)
            rounded_rect(base_width, base_depth, 9);
        hull() {
            translate([0, 0, base_height - 1.2 - eps]) linear_extrude(eps)
                rounded_rect(base_width, base_depth, 9);
            translate([0, 0, base_height - eps]) linear_extrude(eps)
                rounded_rect(base_width - 2.4, base_depth - 2.4, 7.8);
        }
    }
}

module strap_slot() {
    // The 45-degree roof prints above a 17 mm wide, 6 mm tall passage.
    along_x(-base_width/2 - 1, 25, 12)
        linear_extrude(base_width + 2)
            polygon([[0, 0], [17, 0], [17, 6], [8.5, 14.5], [0, 6]]);
}

module saddle() {
    difference() {
        hull() {
            translate([0, (cradle_start + cradle_end)/2, base_height-eps])
                linear_extrude(eps)
                    rounded_rect(cradle_diameter + 13, cradle_end - cradle_start + 6, 5);
            translate([0, (cradle_start + cradle_end)/2, cradle_top-eps])
                linear_extrude(eps)
                    rounded_rect(cradle_diameter + 3, cradle_end - cradle_start, 3);
        }
        along_y(0, cradle_start - 6, screen_axis_height)
            cylinder(d=cradle_diameter, h=cradle_end - cradle_start + 12);
        strap_slot();
    }
}

module screw_passage() {
    // A pointed roof keeps the horizontal hole support-free.
    r = screw_clearance/2;
    linear_extrude(mount_depth + 2*eps) union() {
        circle(r=r, $fn=40);
        polygon([[-r/sqrt(2), -r/sqrt(2)], [0, -r*sqrt(2)], [r/sqrt(2), -r/sqrt(2)]]);
    }
}

module mounting_posts() {
    for (x = [-mount_x, mount_x]) {
        difference() {
            hull() {
                translate([x-7.5, mount_y, base_height-eps]) cube([15, 15, eps]);
                translate([x-5.8, mount_y, mount_z+5.5-eps]) cube([11.6, mount_depth, eps]);
            }
            // The sloped back of the post is trimmed around the M3 nut seat.
            translate([x-5, mount_y+mount_depth, mount_z-3.5]) cube([10, 8.5, 11]);
            along_y(x, mount_y-eps, mount_z) screw_passage();
        }
    }
}

module base() {
    union() {
        foot();
        saddle();
        mounting_posts();
    }
}

module facade_outline() {
    union() {
        translate([0, screen_axis_height]) circle(d=ring_diameter);
        for (side = [-1, 1]) scale([side, 1]) hull() {
            translate([mount_x, base_height+7.5]) rounded_rect(13, 15, 2);
            translate([18.5, screen_axis_height-22]) circle(d=10);
        }
    }
}

module facade() {
    difference() {
        linear_extrude(facade_thickness) facade_outline();
        translate([0, screen_axis_height, -eps])
            cylinder(d1=rear_view_diameter, d2=view_diameter, h=seat_depth+2*eps);
        translate([0, screen_axis_height, seat_depth])
            cylinder(d=pocket_diameter, h=facade_thickness-seat_depth+eps);
        translate([0, screen_axis_height, facade_thickness-0.65])
            cylinder(d1=pocket_diameter, d2=pocket_diameter+1.3, h=0.65+eps);
        for (x = [-mount_x, mount_x]) {
            translate([x, mount_z, -eps]) cylinder(d=screw_clearance, h=facade_thickness+2*eps, $fn=40);
            translate([x, mount_z, facade_thickness-2.8])
                cylinder(d=6.2, h=2.8+eps, $fn=48);
        }
    }
}

module in_front() {
    translate([0, mount_y, 0]) rotate([90, 0, 0]) children();
}

module mock_hardware() {
    glass_height = 12; // Illustrative. The open pocket leaves the dome free.
    sphere_radius = (pow(glass_diameter/2, 2) + pow(glass_height, 2))/(2*glass_height);
    color("#272B34") along_y(0, 0, screen_axis_height)
        cylinder(d=case_diameter, h=case_depth);
    color("#101D34") along_y(0, -0.07, screen_axis_height)
        cylinder(d=46.08, h=0.08);
    // Two access buttons on the original BOX, viewed from the front.
    for (z = [screen_axis_height-7, screen_axis_height+7])
        color("#555C6A") translate([27.3, 5.5, z-3]) cube([2, 5.5, 6]);
    color([0.52, 0.76, 0.90, 0.34]) in_front()
        translate([0, screen_axis_height, seat_depth]) intersection() {
            cylinder(d=glass_diameter, h=glass_height);
            translate([0, 0, glass_height - sphere_radius]) sphere(r=sphere_radius);
        }
}

if (part == "base") {
    base();
} else if (part == "facade") {
    translate([0, -base_height, 0]) facade();
} else if (part == "assemblage") {
    color("#738D92") base();
    color("#738D92") in_front() facade();
    mock_hardware();
} else {
    assert(false, str("Pièce inconnue : ", part));
}
