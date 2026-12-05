// Bob - Waveshare ESP32-S3-Touch-LCD-1.85C-BOX-EN (30685).
// Select a part to export it in its print orientation.
part = "assemblage"; // [assemblage:Assembly, base:Base, facade:Bezel, gabarit:Clip fit gauge]

/* [Dimensions in mm] */
case_diameter = 58;
case_depth = 51.1;
cradle_diametral_clearance = 0.6;
clip_throat = 54.8;
glass_diameter = 50;
glass_diametral_clearance = 0.65;
screen_axis_height = 54;
// Pads on the back of the bezel rest against the original black rim.
face_pad = 1.2;

/* [Hidden] */
$fn = 120;
eps = 0.02;
radius = case_diameter/2;
base_height = 4.8;
base_width = 72;
base_front = -11;
base_back = case_depth + 2.9;
clip_front = 28;
clip_width = 13;
clip_tip = clip_throat/2;
rear_stop = case_depth + 0.55;
ring_diameter = 61.6;
facade_thickness = 5.2;
seat_depth = 1.7;
view_diameter = 47.8;
pocket_diameter = glass_diameter + glass_diametral_clearance;
mount_x = 24;
mount_z = 11.3;
mount_y = -face_pad;
mount_depth = 7;
screw_clearance = 3.4;

assert(radius - clip_tip >= 0.8 && radius - clip_tip <= 2.4,
       "Set clip_throat to 1.6 to 4.8 mm less than the enclosure diameter");
assert(case_depth >= clip_front + clip_width + 4, "The speaker enclosure is required");
assert(screen_axis_height - radius >= 24, "Insufficient USB-C clearance");
assert(glass_diameter >= view_diameter + 1 && pocket_diameter <= ring_diameter - 4,
       "Glass diameter is outside the bezel's supported range");

module rounded_rect(w, h, r) {
    hull() for (x = [-w/2+r, w/2-r], y = [-h/2+r, h/2-r])
        translate([x, y]) circle(r=r, $fn=32);
}

module along_y(x, y, z) {
    translate([x, y, z]) rotate([-90, 0, 0]) children();
}

module foot() {
    depth = base_back - base_front;
    difference() {
        translate([0, (base_front+base_back)/2, 0]) {
            linear_extrude(base_height - 0.8) rounded_rect(base_width, depth, 7);
            hull() {
                translate([0, 0, base_height - 0.8 - eps]) linear_extrude(eps)
                    rounded_rect(base_width, depth, 7);
                translate([0, 0, base_height-eps]) linear_extrude(eps)
                    rounded_rect(base_width-1.6, depth-1.6, 6.2);
            }
        }
        // Open the cutout through the front and bottom for USB-C plug clearance.
        translate([0, 0, -eps]) linear_extrude(base_height+2*eps) hull() {
            translate([0, base_front-9]) circle(r=11, $fn=48);
            translate([0, 10.2]) circle(r=11, $fn=48);
        }
    }
}

module saddle() {
    top = screen_axis_height - 15;
    difference() {
        hull() {
            translate([0, (22.2 + base_back-0.8)/2, base_height-eps]) linear_extrude(eps)
                rounded_rect(58, base_back-22.2-0.8, 3);
            translate([0, (24.7 + base_back-1.3)/2, top-eps]) linear_extrude(eps)
                rounded_rect(54, base_back-24.7-1.3, 2);
        }
        along_y(0, 18, screen_axis_height) cylinder(r=radius+cradle_diametral_clearance/2,
                                                     h=rear_stop-18);
        // A 2 mm ledge at the back touches the lower outside rim of the case.
        along_y(0, 18, screen_axis_height) cylinder(r=radius-2, h=base_back-17);
    }
}

module spring_clips() {
    z = screen_axis_height;
    for (side = [-1, 1]) scale([side, 1, 1]) {
        translate([0, clip_front+clip_width, 0]) rotate([90, 0, 0])
            linear_extrude(clip_width) polygon([
                [radius+2.1, base_height-eps], [radius+1.9, z-27],
                [radius+1.42, z-18], [radius+0.65, z-8],
                [radius+0.12, z+1], [radius-0.45, z+5.5],
                [clip_tip, z+9.5], [clip_tip+0.4, z+10.5],
                [radius+1.3, z+14], [radius+2.8, z+14],
                [radius+2.8, z+10.5], [clip_tip+3.15, z+9.2],
                [radius+2.45, z+5.5], [radius+3.15, z+1],
                [radius+3.7, z-8], [radius+4.55, z-18],
                [radius+6.1, z-23], [radius+6.2, base_height-eps]
            ]);
    }
}

module mounting_posts() {
    r = screw_clearance/2;
    for (x = [-mount_x, mount_x]) {
        difference() {
            hull() {
                translate([x-6.5, mount_y, base_height-eps]) cube([13, 14, eps]);
                translate([x-5.3, mount_y, mount_z+5-eps]) cube([10.6, mount_depth, eps]);
            }
            translate([x-4.8, mount_y+mount_depth, mount_z-3.4]) cube([9.6, 8, 9.5]);
            along_y(x, mount_y-eps, mount_z) linear_extrude(mount_depth+2*eps) union() {
                circle(r=r, $fn=40);
                polygon([[-r/sqrt(2), -r/sqrt(2)], [0, -r*sqrt(2)], [r/sqrt(2), -r/sqrt(2)]]);
            }
        }
    }
}

module base() {
    foot();
    saddle();
    spring_clips();
    mounting_posts();
}

module facade_outline() {
    translate([0, screen_axis_height]) circle(d=ring_diameter);
    for (side = [-1, 1]) scale([side, 1]) hull() {
        translate([mount_x, mount_z]) rounded_rect(12, 13, 2);
        translate([18.7, screen_axis_height-22]) circle(d=10);
    }
}

module facade() {
    difference() {
        linear_extrude(facade_thickness) facade_outline();
        translate([0, screen_axis_height, -eps])
            cylinder(d1=49.4, d2=view_diameter, h=seat_depth+2*eps);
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

module clip_gauge() {
    // Same clip profile and layer orientation as the full base.
    translate([0, -(clip_front-1.4), 0]) intersection() {
        base();
        translate([-base_width/2-1, clip_front-1.4, -eps])
            cube([base_width+2, clip_width+2.8, screen_axis_height+16]);
    }
}

module mock_hardware() {
    glass_height = 12; // Illustrative. The open pocket leaves the dome free.
    sphere_radius = (pow(glass_diameter/2, 2) + pow(glass_height, 2))/(2*glass_height);
    color("#272B34") along_y(0, 0, screen_axis_height)
        cylinder(d=case_diameter, h=case_depth);
    color("#101D34") along_y(0, -0.07, screen_axis_height)
        cylinder(d=46.08, h=0.08);
    for (z = [screen_axis_height-7, screen_axis_height+7])
        color("#727A89") translate([27.5, 8.35, z]) rotate([0, 90, 0])
            linear_extrude(1.35) rounded_rect(6.7, 5.5, 1.3);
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
} else if (part == "gabarit") {
    clip_gauge();
} else if (part == "assemblage") {
    color("#8EA7AB") base();
    color("#8EA7AB") in_front() facade();
    mock_hardware();
} else {
    assert(false, str("Unknown part ", part));
}
